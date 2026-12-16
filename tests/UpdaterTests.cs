using MikuMikuWorld.Updater;
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Threading;
using System.Web.Script.Serialization;

[assembly: AssemblyFileVersion("0.0.0.1")]

internal static class UpdaterTests
{
    static void Require(bool ok, string message)
    {
        if (!ok) throw new Exception(message);
    }

    static void Expect<T>(Action action) where T : Exception
    {
        try { action(); }
        catch (T) { return; }
        throw new Exception("Expected " + typeof(T).Name);
    }

    static void CheckRecovery(string root, string work, string self)
    {
        // Stop a separate updater before it can confirm startup or unwind.
        const string added = "res/textures/defaults/notes1.png";
        string editor = Path.Combine(root, Packages.Editor);
        string before = Packages.Hash(editor);
        string incoming = Path.Combine(work, "new");
        Directory.CreateDirectory(Path.GetDirectoryName(Path.Combine(incoming, added)));
        File.WriteAllText(Path.Combine(incoming, added), "new skin");
        File.WriteAllText(Path.Combine(incoming, Packages.Editor), "new editor");
        var child = new ProcessStartInfo(self, "--interrupt") { UseShellExecute = false, WorkingDirectory = work };
        using (var process = Process.Start(child))
        {
            process.WaitForExit();
            Require(process.ExitCode == 42, "Interrupted updater did not reach startup");
        }
        string pending = Path.Combine(root, UpdateTransaction.Pending);
        Require(File.Exists(pending), "Missing recovery plan");
        string skin = Path.Combine(root, added);
        File.WriteAllText(skin, "edited after interruption");
        Expect<IOException>(() => UpdateTransaction.Recover(root));
        Require(File.ReadAllText(skin) == "edited after interruption" && File.ReadAllText(editor) == "new editor",
                "Changed files must stop recovery before any write");
        File.WriteAllText(skin, "new skin");
        UpdateTransaction.Recover(root);
        UpdateTransaction.Recover(root);
        Require(!File.Exists(pending) && !File.Exists(skin) && Packages.Hash(editor) == before,
                "Interrupted update was not restored");
    }

    static void Main(string[] args)
    {
        if (args[0] == "--interrupt")
        {
            string work = Environment.CurrentDirectory;
            UpdateTransaction.Install(Directory.GetParent(work).FullName, work,
                new List<string> { "res/textures/defaults/notes1.png", Packages.Editor }, () => Environment.Exit(42));
            return;
        }
        if (args[0] == "--exit") return;
        if (args[0] == "--ready")
        {
            string token = Environment.GetEnvironmentVariable("MMW4UC_UPDATE_TOKEN");
            using (var ready = EventWaitHandle.OpenExisting(@"Local\MMW4UC.Ready." + token))
                ready.Set();
            return;
        }
        if (args[0] == "--slow")
        {
            Thread.Sleep(500);
            return;
        }
        string self = Assembly.GetExecutingAssembly().Location;
        Require(!EditorStartup.StartAndConfirm(new ProcessStartInfo(self, "--slow"), 0), "Unconfirmed startup");
        string dist = Path.GetFullPath(args[0]);
        string index = Path.Combine(dist, Packages.IndexName);
        string hash = Packages.Hash(index);
        var json = new JavaScriptSerializer();
        var release = json.Deserialize<UpdateIndex>(File.ReadAllText(index));
        var version = new Version(release.Version);
        Require(Packages.TagVersion("v1.2.3") == new Version(1, 2, 3, 0), "Three-part tag");
        Expect<InvalidDataException>(() => Packages.TagVersion("v1.2.3-preview"));

        // Leave room for the full updater workspace name even under long CI temp paths.
        string root = Path.Combine(Path.GetTempPath(), "MMW " + Guid.NewGuid().ToString("N").Substring(0, 16));
        Directory.CreateDirectory(root);
        try
        {
            var files = release.Packages.SelectMany(p => p.Files).ToList();
            var skins = new[] { "notes1", "notes2", "notes3", "longNoteLine", "stage", "touchLine_eff", "guideColors" }
                .SelectMany(name => new[] { name + ".png", "spr/" + name + ".txt" }).ToArray();
            foreach (string skin in skins)
                Require(files.Any(f => f.Path == "res/textures/defaults/" + skin), "Missing bundled skin " + skin);
            var userFiles = new[] { "app_config.json", "imgui_config.ini", "library/preset.json",
                                    "auto_save/chart.mchmmws", "charts/demo.usc" }
                .Concat(skins.Select(s => "res/textures/" + s)).ToArray();
            Require(!files.Select(f => f.Path).Intersect(userFiles, StringComparer.OrdinalIgnoreCase).Any(),
                    "A legacy updater would overwrite user files");
            foreach (string user in userFiles)
            {
                string path = Path.Combine(root, user);
                Directory.CreateDirectory(Path.GetDirectoryName(path));
                File.WriteAllText(path, "user content");
            }
            string editor = Path.Combine(root, Packages.Editor);
            File.Copy(Assembly.GetExecutingAssembly().Location, editor);
            string oldHash = Packages.Hash(editor);
            var downloads = new List<string>();
            Action<string, string, long> download = (name, dest, limit) => {
                downloads.Add(name);
                File.Copy(Path.Combine(dist, name), dest);
            };
            Func<string> workspace = () => Directory.CreateDirectory(Path.Combine(root, ".mmw-update-" + Guid.NewGuid().ToString("N"))).FullName;
            CheckRecovery(root, workspace(), self);
            var cancel = CancellationToken.None;
            Expect<InvalidDataException>(() => Packages.Prepare(root, workspace(), version, new string('0', 64), download, cancel));
            Expect<InvalidDataException>(() => Packages.Prepare(root, workspace(), version, hash,
                (name, dest, limit) => {
                    download(name, dest, limit);
                    if (name.EndsWith(".zip")) File.AppendAllText(dest, "invalid");
                }, cancel));
            Expect<OperationCanceledException>(() => Packages.Prepare(root, workspace(), version, hash, download, new CancellationToken(true)));

            var file = files[0];
            string original = file.Path;
            foreach (var invalid in new[] { "app_config.json", "library/preset.json", "res/../app_config.json", "res/..\\chart", "C:/test",
                                            "res/textures/NOTES1.PNG", "res/textures/spr/notes2.txt" })
            {
                file.Path = invalid;
                string badIndex = Path.Combine(workspace(), Packages.IndexName);
                File.WriteAllText(badIndex, json.Serialize(release));
                Expect<InvalidDataException>(() => Packages.Prepare(root, workspace(), version, Packages.Hash(badIndex),
                    (name, dest, limit) => File.Copy(badIndex, dest), cancel));
            }
            file.Path = original;

            string work = workspace();
            var staged = Packages.Prepare(root, work, version, hash, download, cancel);
            Expect<IOException>(() => UpdateTransaction.Install(root, work, staged, () =>
                EditorStartup.StartAndConfirm(new ProcessStartInfo(self, "--exit"))));
            Require(Packages.Hash(editor) == oldHash, "Original application was not restored");
            Require(files.Where(f => f.Path != Packages.Editor).All(f => !File.Exists(Path.Combine(root, f.Path))), "New files left behind");

            work = workspace();
            staged = Packages.Prepare(root, work, version, hash, download, cancel);
            bool restarted = false;
            UpdateTransaction.Install(root, work, staged, () =>
                restarted = EditorStartup.StartAndConfirm(new ProcessStartInfo(self, "--ready")));
            Require(restarted && files.All(f => Packages.Hash(Path.Combine(root, f.Path)) == f.Sha256), "Installed files differ");
            Expect<InvalidDataException>(() => Packages.Prepare(root, workspace(), version, hash, download, cancel));

            // Simulate a release changing only the editor and one translation.
            string translation = "res/i18n/ja.csv";
            string language = Path.Combine(root, translation);
            File.Copy(Assembly.GetExecutingAssembly().Location, editor, true);
            File.WriteAllText(language, "old language");
            downloads.Clear();
            work = workspace();
            staged = Packages.Prepare(root, work, version, hash, download, cancel);
            Require(new HashSet<string>(staged).SetEquals(new[] { Packages.Editor, translation }), "Unexpected files staged");
            Require(new HashSet<string>(downloads).SetEquals(new[] { Packages.IndexName, "mmw-update-editor.zip", "mmw-update-i18n.zip" }), "Unchanged groups fetched");
            using (File.Open(editor, FileMode.Open, FileAccess.Read, FileShare.None))
                Expect<IOException>(() => UpdateTransaction.Install(root, work, staged, () => { throw new Exception("should not restart"); }));
            Require(File.ReadAllText(language) == "old language", "Partial install not rolled back");

            foreach (string asset in new[] { "MMW4UC-by-Monchi.zip", "MikuMikuWorld.zip" })
            {
                string zip = Path.Combine(workspace(), asset);
                string prefix = asset == "MikuMikuWorld.zip" ? "MikuMikuWorld/" : "";
                using (var stream = File.Create(zip))
                using (var archive = new ZipArchive(stream, ZipArchiveMode.Create))
                {
                    foreach (string path in new[] { Packages.Editor, translation, "MikuMikuWorld.Updater.exe" })
                    {
                        using (var input = File.OpenRead(Path.Combine(dist, "MikuMikuWorld", path)))
                        using (var output = archive.CreateEntry(prefix + path).Open())
                            input.CopyTo(output);
                    }
                    foreach (string path in userFiles)
                        archive.CreateEntry(prefix + path);
                }
                work = workspace();
                staged = Packages.Prepare(root, work, version, Packages.Hash(zip),
                    (name, dest, limit) => File.Copy(zip, dest), cancel, asset);
                Require(new HashSet<string>(staged).SetEquals(new[] { Packages.Editor, translation }), "Incorrect ZIP update");
                UpdateTransaction.Install(root, work, staged, () => { });
                Require(Packages.EditorVersion(editor) == version, "ZIP version");
                File.Copy(Assembly.GetExecutingAssembly().Location, editor, true);
                File.WriteAllText(language, "old language");
            }
            Require(userFiles.All(p => File.ReadAllText(Path.Combine(root, p)) == "user content"), "User data changed");
            Console.WriteLine("Updater tests passed for {0} files in {1} packages.", files.Count, release.Packages.Length);
        }
        finally { Directory.Delete(root, true); }
    }
}
