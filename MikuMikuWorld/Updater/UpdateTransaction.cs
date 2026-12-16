using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;

namespace MikuMikuWorld.Updater
{
    // Persist the complete plan before replacing the first file. Recovery is repeatable:
    // a file already restored to its previous hash needs no further work.
    internal sealed class UpdateTransaction
    {
        internal const string Pending = ".mmw-update.pending";
        public string DirectoryName { get; set; }
        public Change[] Files { get; set; }

        public sealed class Change
        {
            public string Path { get; set; }
            public string Before { get; set; }
            public string After { get; set; }
        }

        static string CurrentHash(string path)
        {
            if (Directory.Exists(path)) throw new InvalidDataException(path);
            return File.Exists(path) ? Packages.Hash(path) : null;
        }

        internal static void Install(string root, string work, List<string> staged, Action restart)
        {
            var plan = new UpdateTransaction {
                DirectoryName = Path.GetFileName(work),
                Files = staged.OrderBy(f => f == Packages.Editor).Select(file => new Change {
                    Path = file,
                    Before = CurrentHash(Packages.Destination(root, file)),
                    After = Packages.Hash(Packages.Destination(Path.Combine(work, "new"), file))
                }).ToArray()
            };
            if (!String.Equals(plan.Work(root), work, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException(work);

            string pending = Path.Combine(root, Pending);
            string temp = Path.Combine(work, "plan.tmp");
            var bytes = Encoding.UTF8.GetBytes(new JavaScriptSerializer().Serialize(plan));
            using (var stream = new FileStream(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            {
                stream.Write(bytes, 0, bytes.Length);
                stream.Flush(true);
            }
            File.Move(temp, pending); // An unfinished transaction must never be overwritten.
            try
            {
                foreach (var change in plan.Files)
                {
                    string target = Packages.Destination(root, change.Path);
                    string source = Path.Combine(work, "new", change.Path);
                    Directory.CreateDirectory(Path.GetDirectoryName(target));
                    if (change.Before == null)
                        File.Move(source, target);
                    else
                    {
                        string backup = Path.Combine(work, "old", change.Path);
                        Directory.CreateDirectory(Path.GetDirectoryName(backup));
                        File.Replace(source, target, backup);
                    }
                }
                restart();
            }
            catch (Exception installError)
            {
                try { Recover(root); }
                catch (Exception recoveryError) { throw new AggregateException(work, installError, recoveryError); }
                throw;
            }

            // The child may already be editing. Never roll it back on a cleanup error.
            try { File.Delete(pending); }
            catch (Exception error) { throw new AggregateException(work, error); }
        }

        string Work(string root)
        {
            if (!Regex.IsMatch(DirectoryName ?? "", @"\A\.mmw-update-[a-f0-9]{32}\z"))
                throw new InvalidDataException(Pending);
            string work = Path.Combine(root, DirectoryName);
            foreach (string dir in new[] { work, Path.Combine(work, "new"), Path.Combine(work, "old") })
                if (Directory.Exists(dir) && (File.GetAttributes(dir) & FileAttributes.ReparsePoint) != 0)
                    throw new InvalidDataException(dir);
            if (!Directory.Exists(work)) throw new DirectoryNotFoundException(work);
            return work;
        }

        internal static void Recover(string root)
        {
            string pending = Path.Combine(root, Pending);
            if (!File.Exists(pending)) return;
            if ((File.GetAttributes(pending) & FileAttributes.ReparsePoint) != 0)
                throw new InvalidDataException(pending);
            var plan = new JavaScriptSerializer().Deserialize<UpdateTransaction>(File.ReadAllText(pending));
            if (plan == null || plan.Files == null || !plan.Files.Any(f => f.Path == Packages.Editor))
                throw new InvalidDataException(pending);
            string work = plan.Work(root);
            var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            var restore = new List<Action>();
            foreach (var change in plan.Files.Reverse())
            {
                if (!names.Add(change.Path) || !Regex.IsMatch(change.After, @"\A[A-F0-9]{64}\z") ||
                    (change.Before != null && !Regex.IsMatch(change.Before, @"\A[A-F0-9]{64}\z")))
                    throw new InvalidDataException(pending);

                string target = Packages.Destination(root, change.Path);
                string current = CurrentHash(target);
                if (current == change.Before) continue;
                if (current != null && current != change.After)
                    throw new IOException("File changed since update: " + target);

                if (change.Before == null)
                {
                    // Preserve the new file in staging. A retry sees the original absence.
                    string staged = Packages.Destination(Path.Combine(work, "new"), change.Path);
                    if (File.Exists(staged)) throw new IOException(staged);
                    restore.Add(() => File.Move(target, staged));
                }
                else
                {
                    string backup = Packages.Destination(Path.Combine(work, "old"), change.Path);
                    if (CurrentHash(backup) != change.Before) throw new InvalidDataException(backup);
                    if (current == null) restore.Add(() => File.Move(backup, target));
                    else restore.Add(() => File.Replace(backup, target, null));
                }
            }

            // Validate all paths and hashes before touching any of them.
            foreach (var action in restore) action();
            File.Delete(pending);
        }
    }
}
