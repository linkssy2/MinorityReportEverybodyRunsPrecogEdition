using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using System.Threading;

namespace PrecogEdition {
    public static class HdPack {
        const string Prefix = "textures/replacement/";
        const string Font = "menus/256x256_82e978aa633dd490_12.dds";
        const string Journal = "precog-install.pending";
        const long Limit = 64L * 1024 * 1024 * 1024;
        static readonly Regex Texture = new Regex(@"^(menus|precog-hd)/\d+x\d+_[0-9a-f]{16}_\d+\.dds$", RegexOptions.CultureInvariant);
        public static string Relative(string name) {
            if (!name.StartsWith(Prefix, StringComparison.Ordinal)) throw new InvalidDataException("Unexpected texture path: " + name);
            string relative = name.Substring(Prefix.Length);
            if (relative != "precog-hd/manifest.json" && !Texture.IsMatch(relative)) throw new InvalidDataException("Invalid texture path: " + name);
            return relative;
        }
        static void NoLinks(string path) {
            for (var item = new DirectoryInfo(path); item != null; item = item.Parent)
                if (item.Exists && (item.Attributes & FileAttributes.ReparsePoint) != 0) throw new IOException("Texture installation cannot use linked folders: " + item.FullName);
        }
        static void CopyExtras(string source, string target) {
            if (!Directory.Exists(source)) return;
            NoLinks(source);
            Directory.CreateDirectory(target);
            foreach (string file in Directory.GetFiles(source)) {
                if ((File.GetAttributes(file) & FileAttributes.ReparsePoint) != 0) throw new IOException("Linked texture file is not supported.");
                string destination = Path.Combine(target, Path.GetFileName(file));
                if (!File.Exists(destination)) File.Copy(file, destination);
            }
            foreach (string directory in Directory.GetDirectories(source)) CopyExtras(directory, Path.Combine(target, Path.GetFileName(directory)));
        }
        static Dictionary<string,string> Checksums(ZipArchive zip) {
            var entry = zip.GetEntry("SHA256SUMS.txt");
            if (entry == null || entry.Length > 8 * 1024 * 1024) throw new InvalidDataException("Select a Precog HD texture ZIP containing SHA256SUMS.txt.");
            var result = new Dictionary<string,string>(StringComparer.Ordinal);
            using (var reader = new StreamReader(entry.Open())) {
                string line;
                while ((line = reader.ReadLine()) != null) {
                    if (!Regex.IsMatch(line, @"^[0-9a-f]{64}  [^\r\n]+$")) throw new InvalidDataException("Invalid checksum record.");
                    string name = line.Substring(66);
                    if (result.ContainsKey(name)) throw new InvalidDataException("Duplicate checksum record.");
                    result.Add(name, line.Substring(0,64));
                }
            }
            return result;
        }
        public static void Extract(string archive, string stage, Action<string> progress, CancellationToken cancel) {
            if (Directory.Exists(stage)) throw new IOException("Staging directory already exists.");
            NoLinks(Path.GetDirectoryName(stage));
            using (var zip = ZipFile.OpenRead(archive)) {
                if (zip.Entries.Count > 20000) throw new InvalidDataException("Too many ZIP entries.");
                var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                foreach (var entry in zip.Entries) {
                    if (!names.Add(entry.FullName)) throw new InvalidDataException("Duplicate ZIP entry.");
                    if (entry.FullName.Contains("\\") || entry.FullName.StartsWith("/") || entry.FullName.Contains(":") || entry.FullName.Split('/').Any(p=>p==".." || p==".")) throw new InvalidDataException("Unsafe ZIP entry.");
                    if (((entry.ExternalAttributes >> 16) & 0xF000) == 0xA000) throw new InvalidDataException("Linked ZIP entries are not supported.");
                }
                var hashes = Checksums(zip);
                var files = zip.Entries.Where(e=>e.FullName.StartsWith(Prefix, StringComparison.Ordinal) && !e.FullName.EndsWith("/")).ToArray();
                if (!files.Any(e=>e.FullName==Prefix+"precog-hd/manifest.json") || !files.Any(e=>e.FullName.StartsWith(Prefix+"precog-hd/") && e.FullName.EndsWith(".dds"))) throw new InvalidDataException("This ZIP does not contain a Precog HD pack.");
                long total = 0;
                foreach (var file in files) {
                    Relative(file.FullName);
                    if (!hashes.ContainsKey(file.FullName) || file.Length <= 0 || file.Length > 512L*1024*1024) throw new InvalidDataException("Missing checksum or invalid file size: " + file.FullName);
                    total = checked(total + file.Length);
                }
                if (total > Limit) throw new InvalidDataException("The expanded texture pack is too large.");
                var drive = new DriveInfo(Path.GetPathRoot(Path.GetFullPath(stage)));
                if (drive.AvailableFreeSpace < total + 512L*1024*1024) throw new IOException("Not enough free space to stage the texture pack safely.");
                Directory.CreateDirectory(stage);
                int count = 0; byte[] buffer = new byte[1024*1024];
                foreach (var entry in files) {
                    cancel.ThrowIfCancellationRequested();
                    string output = Path.Combine(stage, Relative(entry.FullName).Replace('/', Path.DirectorySeparatorChar));
                    Directory.CreateDirectory(Path.GetDirectoryName(output));
                    using (var input = entry.Open()) using (var file = new FileStream(output, FileMode.CreateNew, FileAccess.Write, FileShare.None)) using (var hash = SHA256.Create()) {
                        long written = 0; int read;
                        while ((read = input.Read(buffer,0,buffer.Length)) > 0) {
                            cancel.ThrowIfCancellationRequested(); written += read;
                            if (written > entry.Length) throw new InvalidDataException("Expanded ZIP entry exceeded its declared length.");
                            file.Write(buffer,0,read); hash.TransformBlock(buffer,0,read,null,0);
                        }
                        hash.TransformFinalBlock(buffer,0,0);
                        string digest = BitConverter.ToString(hash.Hash).Replace("-", "").ToLowerInvariant();
                        if (written != entry.Length || digest != hashes[entry.FullName]) throw new InvalidDataException("Texture checksum failed: " + entry.FullName);
                    }
                    if (output.EndsWith(".dds", StringComparison.OrdinalIgnoreCase)) {
                        using (var reader = new BinaryReader(File.OpenRead(output)))
                            if (reader.BaseStream.Length < 128 || reader.ReadUInt32() != 0x20534444 || reader.ReadUInt32() != 124) throw new InvalidDataException("Invalid DDS header: " + entry.FullName);
                    }
                    count++;
                    if (count % 10 == 0 || count == files.Length) progress("Checking HD textures: " + count + " / " + files.Length);
                }
                string manifest = File.ReadAllText(Path.Combine(stage,"precog-hd","manifest.json"));
                if (!Regex.IsMatch(manifest, "\"inventory_sha256\"\\s*:\\s*\"70302b86a56d75d4f927fdc05fd3b26347d054b4f1ee5ab2285c810782f93345\"")) throw new InvalidDataException("This texture pack is not for the supported Minority Report revision.");
            }
        }
        public static void Recover(string root) {
            string textures = Path.Combine(root,"textures"), journal = Path.Combine(textures,Journal);
            if (!File.Exists(journal)) return;
            NoLinks(textures);
            string[] names = File.ReadAllLines(journal);
            if (names.Length != 2 || !Regex.IsMatch(names[0], @"^\.precog-stage-[0-9a-f]{32}$") || !Regex.IsMatch(names[1], @"^precog-backup-[0-9a-f]{32}$")) throw new IOException("Invalid texture recovery journal; installation needs manual recovery.");
            string current=Path.Combine(textures,"replacement"), backup=Path.Combine(textures,names[1]);
            if (!Directory.Exists(current) && Directory.Exists(backup)) Directory.Move(backup,current);
            if (!Directory.Exists(current)) throw new IOException("Texture recovery could not find the previous pack.");
            File.Delete(journal);
        }
        public static string Commit(string root, string stage, Action guard) {
            string textures = Path.Combine(root,"textures"), current = Path.Combine(textures,"replacement");
            string backup = Path.Combine(textures,"precog-backup-" + Guid.NewGuid().ToString("N"));
            string journal = Path.Combine(textures,Journal);
            NoLinks(textures); NoLinks(current); NoLinks(stage);
            if (Path.GetDirectoryName(Path.GetFullPath(stage)) != Path.GetFullPath(textures) || !Regex.IsMatch(Path.GetFileName(stage), @"^\.precog-stage-[0-9a-f]{32}$")) throw new IOException("Invalid staging location.");
            if (File.Exists(journal)) throw new IOException("Recover the previous texture installation first.");
            guard();
            // Merge only files absent from the new pack; unrelated packs are preserved.
            CopyExtras(current, stage);
            string oldFont = Path.Combine(current,Font.Replace('/',Path.DirectorySeparatorChar));
            if (File.Exists(oldFont)) {
                Directory.CreateDirectory(Path.Combine(stage,"menus"));
                File.Copy(oldFont,Path.Combine(stage,Font.Replace('/',Path.DirectorySeparatorChar)),true);
            }
            guard(); bool moved = false;
            using (var stream = new FileStream(journal,FileMode.CreateNew,FileAccess.Write,FileShare.None)) {
                using (var writer = new StreamWriter(stream, new System.Text.UTF8Encoding(false), 1024, true)) {
                    writer.WriteLine(Path.GetFileName(stage)); writer.WriteLine(Path.GetFileName(backup)); writer.Flush();
                }
                stream.Flush(true);
            }
            try {
                if (Directory.Exists(current)) { Directory.Move(current,backup); moved = true; }
                Directory.Move(stage,current);
            } catch {
                if (moved && !Directory.Exists(current)) Directory.Move(backup,current);
                if (Directory.Exists(current)) File.Delete(journal);
                throw;
            }
            File.Delete(journal);
            return moved ? backup : null;
        }
        public static string Install(string root, string archive, Action<string> progress, CancellationToken cancel, Action guard) {
            using (var gate=new Mutex(false,"Local\\MinorityReportPrecogLaunchGate")) {
            bool acquired;try {acquired=gate.WaitOne(0);}catch(AbandonedMutexException){acquired=true;}
            if(!acquired)throw new IOException("Another launch or texture installation is in progress.");
            try {
            guard(); Recover(root);
            string textures=Path.Combine(root,"textures"); NoLinks(textures); Directory.CreateDirectory(textures);
            string stage=Path.Combine(textures,".precog-stage-"+Guid.NewGuid().ToString("N"));
            try {
                Extract(archive,stage,progress,cancel);
                cancel.ThrowIfCancellationRequested(); progress("Installing verified textures…");
                return Commit(root,stage,()=> {cancel.ThrowIfCancellationRequested(); guard();});
            } finally {
                // Only this operation's private staging directory is removed; backups are retained.
                if (Directory.Exists(stage)) Directory.Delete(stage,true);
            }
            } finally {gate.ReleaseMutex();}
            }
        }
    }
}
