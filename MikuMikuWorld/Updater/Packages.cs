using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using System.Threading;
using System.Web.Script.Serialization;

namespace MikuMikuWorld.Updater
{
    internal sealed class UpdateIndex
    {
        public string Version { get; set; }
        public Package[] Packages { get; set; }
    }

    internal sealed class Package
    {
        public string Name { get; set; }
        public string Sha256 { get; set; }
        public PackageFile[] Files { get; set; }
    }

    internal sealed class PackageFile
    {
        public string Path { get; set; }
        public string Sha256 { get; set; }
    }

    internal static class Packages
    {
        internal const string Editor = "MikuMikuWorld.exe";
        internal const string IndexName = "mmw-update.json";
        const long MaxSize = 512L * 1024 * 1024;

        internal static string Hash(string path)
        {
            using (var sha = SHA256.Create())
            using (var input = File.OpenRead(path))
                return BitConverter.ToString(sha.ComputeHash(input)).Replace("-", "");
        }

        static bool Matches(string path, string hash)
        {
            return File.Exists(path) && String.Equals(Hash(path), hash, StringComparison.OrdinalIgnoreCase);
        }

        static bool IsApplicationFile(string relative)
        {
            // Existing installs use these paths for custom skins. Only defaults/ is shipped.
            if (Regex.IsMatch(relative, @"\Ares/textures/(spr/|(?:notes[123]|longNoteLine|stage|touchLine_eff|guideColors)\.png\z)",
                              RegexOptions.IgnoreCase | RegexOptions.CultureInvariant))
                return false;

            return relative == Editor || relative == "MikuMikuWorld.Updater.exe" ||
                   relative == "libcrypto-3-x64.dll" || relative == "libssl-3-x64.dll" ||
                   relative == "tools/ffmpeg.exe" || relative == "tools/README.txt" ||
                   relative.StartsWith("res/", StringComparison.Ordinal);
        }

        static string Destination(string root, string relative)
        {
            // Only application-owned paths may be replaced. Never extract an archive by entry name.
            if (!IsApplicationFile(relative)) throw new InvalidDataException(relative);

            string path = root;
            foreach (string part in relative.Split('/'))
            {
                if (part.Length == 0 || part.EndsWith(".") || part.EndsWith(" ") ||
                    part.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0 ||
                    Regex.IsMatch(part, @"^(CON|PRN|AUX|NUL|COM\d|LPT\d)(\.|$)", RegexOptions.IgnoreCase))
                    throw new InvalidDataException(relative);
                path = Path.Combine(path, part);
                if ((File.Exists(path) || Directory.Exists(path)) &&
                    (File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0)
                    throw new InvalidDataException(relative);
            }
            return path;
        }

        internal static Version TagVersion(string tag)
        {
            if (!Regex.IsMatch(tag, @"\Av[0-9]+(\.[0-9]+){2,3}\z"))
                throw new InvalidDataException(tag);
            var v = new Version(tag.Substring(1));
            return new Version(v.Major, v.Minor, v.Build, Math.Max(v.Revision, 0));
        }

        internal static Version EditorVersion(string path)
        {
            var info = FileVersionInfo.GetVersionInfo(path);
            return new Version(info.FileMajorPart, info.FileMinorPart, info.FileBuildPart, info.FilePrivatePart);
        }

        static string Stage(string work, string relative, ZipArchiveEntry entry, ref long total)
        {
            if (entry == null || entry.Length > MaxSize - total) throw new InvalidDataException(relative);
            total += entry.Length;
            string target = Path.Combine(work, "new", relative);
            Directory.CreateDirectory(Path.GetDirectoryName(target));
            using (var input = entry.Open())
            using (var output = new FileStream(target, FileMode.CreateNew))
                input.CopyTo(output);
            return target;
        }

        // Older manually published releases have a single ZIP with files directly at its root.
        static List<string> PrepareZip(string root, string work, string zip, CancellationToken cancel)
        {
            var staged = new List<string>();
            long total = 0;
            using (var stream = File.OpenRead(zip))
            using (var archive = new ZipArchive(stream, ZipArchiveMode.Read))
            {
                string prefix = archive.GetEntry(Editor) != null ? "" : "MikuMikuWorld/";
                foreach (var entry in archive.Entries)
                {
                    cancel.ThrowIfCancellationRequested();
                    string name = entry.FullName.Replace('\\', '/');
                    if (!name.StartsWith(prefix, StringComparison.Ordinal) || name.EndsWith("/")) continue;
                    string relative = name.Substring(prefix.Length);
                    if (!IsApplicationFile(relative)) continue;
                    string target = Destination(root, relative);
                    string source = Stage(work, relative, entry, ref total);
                    if (!Matches(target, Hash(source))) staged.Add(relative);
                }
            }
            return staged;
        }

        internal static List<string> Prepare(string root, string work, Version version, string assetHash,
                                             Action<string, string, long> download, CancellationToken cancel,
                                             string asset = IndexName)
        {
            if (asset != IndexName && asset != "MMW4UC-by-Monchi.zip" && asset != "MikuMikuWorld.zip")
                throw new InvalidDataException(asset);
            if (version <= EditorVersion(Path.Combine(root, Editor))) throw new InvalidDataException(Editor);
            cancel.ThrowIfCancellationRequested();
            string path = Path.Combine(work, asset);
            download(asset, path, asset == IndexName ? 1024 * 1024 : MaxSize);
            if (!Matches(path, assetHash)) throw new InvalidDataException(asset);
            var staged = asset == IndexName
                ? PrepareGroups(root, work, version, path, download, cancel)
                : PrepareZip(root, work, path, cancel);
            if (!staged.Contains(Editor) || EditorVersion(Path.Combine(work, "new", Editor)) != version)
                throw new InvalidDataException(Editor);
            return staged;
        }

        // The release API pins the index. The index in turn pins every ZIP and its unpacked files.
        static List<string> PrepareGroups(string root, string work, Version version, string indexPath,
                                          Action<string, string, long> download, CancellationToken cancel)
        {
            var index = new JavaScriptSerializer().Deserialize<UpdateIndex>(File.ReadAllText(indexPath));
            if (new Version(index.Version) != version)
                throw new InvalidDataException(index.Version);

            var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            var staged = new List<string>();
            long total = 0;
            foreach (var package in index.Packages)
            {
                if (!Regex.IsMatch(package.Name, @"\Ammw-update-[a-z0-9]+\.zip\z"))
                    throw new InvalidDataException(package.Name);
                var changed = new List<PackageFile>();
                foreach (var file in package.Files)
                {
                    cancel.ThrowIfCancellationRequested();
                    if (!names.Add(file.Path) || !Regex.IsMatch(file.Sha256, @"\A[a-fA-F0-9]{64}\z"))
                        throw new InvalidDataException(file.Path);
                    if (!Matches(Destination(root, file.Path), file.Sha256))
                        changed.Add(file);
                }
                if (changed.Count == 0) continue;

                string zip = Path.Combine(work, package.Name);
                download(package.Name, zip, MaxSize);
                if (!Matches(zip, package.Sha256)) throw new InvalidDataException(package.Name);
                using (var stream = File.OpenRead(zip))
                using (var archive = new ZipArchive(stream, ZipArchiveMode.Read))
                {
                    foreach (var file in changed)
                    {
                        cancel.ThrowIfCancellationRequested();
                        string target = Stage(work, file.Path, archive.GetEntry(file.Path), ref total);
                        if (!Matches(target, file.Sha256)) throw new InvalidDataException(file.Path);
                        staged.Add(file.Path);
                    }
                }
                File.Delete(zip);
            }
            return staged;
        }

        // Stage on the installation volume. Keep the previous files until the replacement starts.
        internal static void Apply(string root, string work, List<string> staged, Action restart)
        {
            var applied = new Stack<string>();
            try
            {
                foreach (string file in staged.OrderBy(f => f == Editor))
                {
                    string target = Destination(root, file);
                    Directory.CreateDirectory(Path.GetDirectoryName(target));
                    if (File.Exists(target))
                    {
                        string backup = Path.Combine(work, "old", file);
                        Directory.CreateDirectory(Path.GetDirectoryName(backup));
                        File.Move(target, backup);
                    }
                    applied.Push(file);
                    File.Move(Path.Combine(work, "new", file), target);
                }
                restart();
            }
            catch (Exception cause)
            {
                var errors = new List<Exception>();
                foreach (string file in applied)
                {
                    try
                    {
                        string target = Destination(root, file);
                        string backup = Path.Combine(work, "old", file);
                        File.Delete(target);
                        if (File.Exists(backup)) File.Move(backup, target);
                    }
                    catch (Exception e) { errors.Add(e); }
                }
                if (errors.Count != 0)
                {
                    errors.Insert(0, cause);
                    throw new AggregateException(work, errors);
                }
                throw;
            }
        }
    }
}
