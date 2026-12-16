using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Net;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace MikuMikuWorld.Updater
{
    internal static class Program
    {
        const string Releases = "https://github.com/monti114514/MikuMikuWorld4UC-by-Monchi/releases/download/";
        static readonly string Root = AppDomain.CurrentDomain.BaseDirectory;
        static bool japanese;
        static string Text(string en, string ja) { return japanese ? ja : en; }

        static void Download(string tag, string name, string path, long limit,
                             CancellationToken cancel, IProgress<int> progress)
        {
            var url = new Uri(Releases + tag + "/" + name);
            for (int redirects = 0; redirects < 5; redirects++)
            {
                cancel.ThrowIfCancellationRequested();
                if (url.Scheme != Uri.UriSchemeHttps || !url.IsDefaultPort ||
                    (url.Host != "github.com" && !url.Host.EndsWith(".githubusercontent.com", StringComparison.Ordinal)))
                    throw new InvalidDataException(name);
                var request = (HttpWebRequest)WebRequest.Create(url);
                request.UserAgent = "MikuMikuWorld4UC-by-Monchi";
                request.AllowAutoRedirect = false;
                request.Timeout = request.ReadWriteTimeout = 30000;
                using (cancel.Register(request.Abort))
                using (var response = (HttpWebResponse)request.GetResponse())
                {
                    if ((int)response.StatusCode >= 300 && (int)response.StatusCode < 400)
                    {
                        url = new Uri(url, response.Headers["Location"]);
                        continue;
                    }
                    long size = response.ContentLength;
                    if (response.StatusCode != HttpStatusCode.OK || size > limit)
                        throw new InvalidDataException(name);
                    using (var input = response.GetResponseStream())
                    using (var output = new FileStream(path, FileMode.CreateNew))
                    {
                        var buffer = new byte[81920];
                        int read;
                        while ((read = input.Read(buffer, 0, buffer.Length)) != 0)
                        {
                            cancel.ThrowIfCancellationRequested();
                            if (output.Length + read > limit) throw new InvalidDataException(name);
                            output.Write(buffer, 0, read);
                            if (size > 0) progress.Report((int)Math.Min(100, output.Length * 100 / size));
                        }
                    }
                    return;
                }
            }
            throw new InvalidDataException(name);
        }

        static void WaitForEditor(int pid)
        {
            Process editor;
            try { editor = Process.GetProcessById(pid); }
            catch (ArgumentException) { return; } // Normal exit before the updater started.
            using (editor)
            {
                if (!editor.WaitForExit(30000))
                    throw new TimeoutException(Text("Please close the editor.", "エディターを終了してください。"));
            }
        }

        static ProcessStartInfo RestartInfo()
        {
            return new ProcessStartInfo(Path.Combine(Root, Packages.Editor), "--after-update")
                   { WorkingDirectory = Root, UseShellExecute = false };
        }

        static void RestoreInterruptedUpdate(int pid)
        {
            try
            {
                if (pid > 0) WaitForEditor(pid);
                if (!File.Exists(Path.Combine(Root, UpdateTransaction.Pending))) return;
                UpdateTransaction.Recover(Root);
                MessageBox.Show(Text("An interrupted update was rolled back. The previous version will open.",
                    "中断された更新を取り消しました。更新前のバージョンを起動します。"), "MikuMikuWorld");
                using (var previous = Process.Start(RestartInfo()))
                    if (previous == null) throw new IOException(Packages.Editor);
            }
            catch (Exception error)
            {
                MessageBox.Show(Text("Recovery could not finish. Keep the .mmw-update folders in ",
                    "復旧を完了できませんでした。.mmw-update フォルダを残してください。\n") + Root + "\n\n" + error.Message,
                    "MikuMikuWorld", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        [STAThread]
        static void Main(string[] args)
        {
            // Double-clicking the recovery copy must not roll back a live installation.
            string name = @"Local\MMW4UC.Update." + Root.ToUpperInvariant().Replace('\\', '/');
            bool created;
            using (var guard = new Mutex(false, name, out created))
                if (created) Run(args);
        }

        static void Run(string[] args)
        {
            int pid = 0;
            if ((args.Length == 2 && Int32.TryParse(args[0], out pid) && args[1] == "--recover") ||
                (args.Length == 0 && AppDomain.CurrentDomain.FriendlyName == "MikuMikuWorld.Updater.running.exe"))
            {
                japanese = System.Globalization.CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "ja";
                RestoreInterruptedUpdate(pid);
                return;
            }
            if (args.Length != 5 || !Int32.TryParse(args[0], out pid)) return;
            japanese = args[4] == "ja";
            if (File.Exists(Path.Combine(Root, UpdateTransaction.Pending)))
            {
                RestoreInterruptedUpdate(pid);
                return;
            }
            ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            using (var cancel = new CancellationTokenSource())
            using (var form = new Form {
                Text = "MikuMikuWorld " + args[1], ClientSize = new Size(420, 118),
                StartPosition = FormStartPosition.CenterScreen, FormBorderStyle = FormBorderStyle.FixedDialog,
                MaximizeBox = false, MinimizeBox = false, Font = SystemFonts.MessageBoxFont })
            {
                var label = new Label { Left = 15, Top = 15, Width = 390, Text = Text("Preparing update…", "更新を準備しています…") };
                var bar = new ProgressBar { Left = 15, Top = 40, Width = 390, Height = 18 };
                var button = new Button { Left = 294, Top = 74, Width = 110, Height = 28, Text = Text("Cancel", "キャンセル") };
                form.Controls.AddRange(new Control[] { label, bar, button });
                bool finished = false;
                button.Click += (s, e) => { button.Enabled = false; cancel.Cancel(); };
                form.FormClosing += (s, e) => {
                    if (finished) return;
                    e.Cancel = true;
                    if (button.Enabled) button.PerformClick();
                };
                form.Shown += async (s, e) => {
                    var work = Path.Combine(Root, ".mmw-update-" + Guid.NewGuid().ToString("N"));
                    bool canRestart = false, keepBackup = false;
                    var progress = new Progress<int>(value => bar.Value = value);
                    var status = new Progress<string>(value => { label.Text = value; bar.Value = 0; });
                    try
                    {
                        await Task.Run(() => WaitForEditor(pid));
                        canRestart = true;
                        var staged = await Task.Run(() => {
                            Directory.CreateDirectory(work);
                            return Packages.Prepare(Root, work, Packages.TagVersion(args[1]), args[3],
                                (name, path, limit) => {
                                    ((IProgress<string>)status).Report(Text("Downloading  ", "ダウンロード中  ") + name);
                                    Download(args[1], name, path, limit, cancel.Token, progress);
                                    ((IProgress<string>)status).Report(Text("Verifying files…", "ファイルを確認しています…"));
                                }, cancel.Token, args[2]);
                        });
                        cancel.Token.ThrowIfCancellationRequested();
                        button.Enabled = false;
                        label.Text = Text("Installing and restarting…", "更新して再起動しています…");
                        bar.Style = ProgressBarStyle.Marquee;
                        await Task.Run(() => UpdateTransaction.Install(Root, work, staged, () => {
                            keepBackup = !EditorStartup.StartAndConfirm(RestartInfo());
                        }));
                        if (keepBackup)
                            MessageBox.Show(form, Text("Editor startup could not be confirmed. Backups are in ",
                                "起動完了を確認できなかったため、バックアップを残しました。\n") + work, form.Text,
                                MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    }
                    catch (Exception ex)
                    {
                        keepBackup = ex is AggregateException;
                        if (keepBackup || !cancel.IsCancellationRequested)
                        {
                            string message = keepBackup
                                ? Text("Could not restore all files. Backups are in ", "復元できなかったファイルがあります。バックアップ先  ") + work
                                : Text("Update failed. No update was applied.", "更新に失敗しました。更新は適用されていません。");
                            MessageBox.Show(form, message + "\n\n" + ex.Message, form.Text, MessageBoxButtons.OK, MessageBoxIcon.Error);
                        }
                        if (canRestart && !keepBackup)
                        {
                            try
                            {
                                using (var previous = Process.Start(RestartInfo()))
                                    if (previous == null) throw new IOException(Packages.Editor);
                            }
                            catch (Exception error) { MessageBox.Show(form, error.Message, form.Text); }
                        }
                    }
                    finally
                    {
                        if (!keepBackup && Directory.Exists(work))
                        {
                            try { Directory.Delete(work, true); }
                            catch (IOException) { }
                            catch (UnauthorizedAccessException) { }
                        }
                        finished = true;
                        form.Close();
                    }
                };
                Application.Run(form);
            }
        }
    }
}
