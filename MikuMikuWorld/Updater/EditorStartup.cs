using System;
using System.Diagnostics;
using System.IO;
using System.Threading;

namespace MikuMikuWorld.Updater
{
    internal static class EditorStartup
    {
        // Only roll back after the child has exited. A slow but live editor may have
        // a modal startup dialog open, so leave both the install and backup intact.
        internal static bool StartAndConfirm(ProcessStartInfo start, int timeoutMs = 120000)
        {
            string token = Guid.NewGuid().ToString("N");
            start.UseShellExecute = false;
            start.EnvironmentVariables["MMW4UC_UPDATE_TOKEN"] = token;
            using (var ready = new EventWaitHandle(false, EventResetMode.ManualReset, @"Local\MMW4UC.Ready." + token))
            using (var editor = Process.Start(start))
            {
                if (editor == null) throw new IOException(start.FileName);
                var timer = Stopwatch.StartNew();
                while (!ready.WaitOne(100))
                {
                    if (editor.HasExited)
                    {
                        // The editor may have signaled and then closed between checks.
                        if (ready.WaitOne(0)) return true;
                        throw new IOException("Editor exited during initialization.");
                    }
                    if (timer.ElapsedMilliseconds >= timeoutMs) return false;
                }
                return true;
            }
        }
    }
}
