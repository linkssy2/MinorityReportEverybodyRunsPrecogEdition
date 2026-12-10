using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Web.Script.Serialization;

namespace PrecogEdition {
    public sealed class ReleaseFile { public string path; public string sha256; public long bytes; }
    public sealed class ReleaseManifest {
        public int format; public string product; public string version; public string game_xbe_sha1;
        public bool build_passed; public bool windows_startup_passed;
        public string verified_exe_sha256; public string verified_dll_sha256;
        public List<ReleaseFile> files;
    }
    public sealed class UpdateOffer {
        public string from_version; public string version; public string archive; public string sha256;
        public long bytes; public string manifest_sha256;
        public string url; public string release_url;
    }
    public sealed class UpdateRecord { public string path; public bool existed; public string old_hash; public string new_hash; }
    public sealed class UpdateJournal { public List<UpdateRecord> files; }
    public static class ReleaseUpdate {
        public const string Repository = "linkssy2/MinorityReportEverybodyRunsPrecogEdition";
        public const string Product = "MinorityReportPrecogEdition";
        public const string ManifestName = "release-manifest.json";
        const string StageName = ".precog-update";
        static readonly JavaScriptSerializer Json = new JavaScriptSerializer { MaxJsonLength = 8*1024*1024 };
        public static string Hash(string file) { using(var stream=File.OpenRead(file))using(var hash=SHA256.Create())return BitConverter.ToString(hash.ComputeHash(stream)).Replace("-","").ToLowerInvariant(); }
        static bool Digest(string text) {return text!=null && Regex.IsMatch(text,@"^[0-9a-f]{64}$");}
        public static Version VersionOf(string text) {
            if(text==null || !Regex.IsMatch(text,@"^\d{1,4}\.\d{1,4}\.\d{1,4}$"))throw new InvalidDataException("Invalid release version.");
            return new Version(text);
        }
        public static string Safe(string root,string name) {
            if(string.IsNullOrEmpty(name) || name.Contains("\\") || name.Split('/').Any(p=>p.Length==0 || p=="." || p==".." || p.EndsWith(".") || p.EndsWith(" ") || Regex.IsMatch(p,@"[\x00-\x1f:<>""|?*]") || Regex.IsMatch(p,@"^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\..*)?$",RegexOptions.IgnoreCase)))throw new InvalidDataException("Unsafe update path.");
            string path=Path.GetFullPath(root);
            foreach(string part in new[]{""}.Concat(name.Split('/'))) {
                if(part.Length>0)path=Path.Combine(path,part);
                if((File.Exists(path)||Directory.Exists(path)) && (File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0)throw new IOException("Linked update paths are not supported.");
            }
            return path;
        }
        public static bool Owned(string name) {
            if(name=="recomplauncher.json" || name=="tools/recomplauncher.py" || name!=null && (name.StartsWith("tools/python/",StringComparison.Ordinal) || name.StartsWith("tools/setup/",StringComparison.Ordinal)))return true;
            if(new[]{"Play Precog Edition.exe","Precog Edition Launcher.exe","Play Precog Edition.sh","README-LINUX.txt",ManifestName}.Contains(name))return true;
            if(new[]{"GameData/MinorityReport.exe","GameData/MinorityReport.dll","GameData/d3dcompiler_47.dll","GameData/Precog Update.exe","GameData/Precog Shader Prep.exe","GameData/README.txt"}.Contains(name))return true;
            if(name!=null && name.StartsWith("GameData/shader-sources/",StringComparison.Ordinal))return true;
            if(Regex.IsMatch(name??"",@"^GameData/pipeline-recipes/[0-9a-f]{16}\.pso$"))return true;
            if(Regex.IsMatch(name??"",@"^GameData/(msvcp140[^/]*|vcruntime140[^/]*|concrt140)\.dll$"))return true;
            return name!=null && (name.StartsWith("GameData/compiler/",StringComparison.Ordinal) && !name.StartsWith("GameData/compiler/work/",StringComparison.Ordinal) || name.StartsWith("GameData/licenses/",StringComparison.Ordinal) || name.StartsWith("GameData/linux/",StringComparison.Ordinal));
        }
        public static ReleaseManifest ReadManifest(string file) {
            if(new FileInfo(file).Length>8*1024*1024)throw new InvalidDataException("Release manifest too large.");
            var m=Json.Deserialize<ReleaseManifest>(File.ReadAllText(file));Validate(m);return m;
        }
        public static void Validate(ReleaseManifest m) {
            if(m==null || m.format!=1 || m.product!=Product || m.game_xbe_sha1!="3ebd5be4c69767b9c3e690d0483faca4d5efa36f" || !m.build_passed || !m.windows_startup_passed || m.files==null || m.files.Count>5000)throw new InvalidDataException("Release lacks a verified compatible game build.");
            VersionOf(m.version);var names=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach(var f in m.files) {
                if(f==null || !Owned(f.path) || f.path==ManifestName || !names.Add(f.path) || !Digest(f.sha256) || f.bytes<=0 || f.bytes>1024L*1024*1024)throw new InvalidDataException("Invalid release file record.");
                Safe(Path.GetTempPath(),f.path);
            }
            foreach(string name in new[]{"Play Precog Edition.exe","Precog Edition Launcher.exe","GameData/Precog Update.exe","GameData/MinorityReport.exe","GameData/MinorityReport.dll"})
                if(!m.files.Any(f=>f.path==name))throw new InvalidDataException("Incomplete prebuilt release.");
            if(m.files.Single(f=>f.path=="GameData/MinorityReport.exe").sha256!=m.verified_exe_sha256 || m.files.Single(f=>f.path=="GameData/MinorityReport.dll").sha256!=m.verified_dll_sha256)throw new InvalidDataException("Verification does not match the shipped game binaries.");
        }
        static byte[] Download(string url,long limit) {
            if(!url.StartsWith("https://api.github.com/repos/"+Repository+"/",StringComparison.Ordinal) && !url.StartsWith("https://github.com/"+Repository+"/releases/download/",StringComparison.Ordinal))throw new InvalidDataException("Unexpected release host.");
            ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
            var request=(HttpWebRequest)WebRequest.Create(url);request.UserAgent="PrecogEditionLauncher/0.1.0";request.Timeout=15000;request.ReadWriteTimeout=15000;
            using(var response=request.GetResponse())using(var input=response.GetResponseStream())using(var output=new MemoryStream()) {
                byte[] buffer=new byte[65536];int read;
                while((read=input.Read(buffer,0,buffer.Length))>0) {if(output.Length+read>limit)throw new InvalidDataException("Release metadata exceeds size limit.");output.Write(buffer,0,read);}
                return output.ToArray();
            }
        }
        public static UpdateOffer Check(string root) {
            if(Environment.GetEnvironmentVariable("RECOMPLAUNCHER")=="1")return null;
            var current=ReadManifest(Path.Combine(root,ManifestName));
            object[] releases;
            try {releases=Json.DeserializeObject(Encoding.UTF8.GetString(Download("https://api.github.com/repos/"+Repository+"/releases?per_page=30",4*1024*1024))) as object[];}
            catch(WebException error) {var response=error.Response as HttpWebResponse;if(response!=null && response.StatusCode==HttpStatusCode.NotFound)return null;throw;}
            if(releases==null)throw new InvalidDataException("Unexpected release response.");
            UpdateOffer best=null;
            foreach(var item in releases) {
                var release=item as Dictionary<string,object>;if(release==null || !release.ContainsKey("draft") || !release.ContainsKey("prerelease") || !Equals(release["draft"],false) || !Equals(release["prerelease"],false))continue;
                string tag=Convert.ToString(release["tag_name"]),version=tag.StartsWith("v")?tag.Substring(1):tag;
                if(!Regex.IsMatch(version,@"^\d{1,4}\.\d{1,4}\.\d{1,4}$") || VersionOf(version)<=VersionOf(current.version))continue;
                string name="precog-update-from-"+current.version+".json";
                var assets=release["assets"] as object[];if(assets==null)continue;
                string baseUrl="https://github.com/"+Repository+"/releases/download/"+tag+"/";
                if(!assets.OfType<Dictionary<string,object>>().Any(a=>Convert.ToString(a["name"])==name && Convert.ToString(a["browser_download_url"])==baseUrl+name && Convert.ToString(a["state"])=="uploaded"))continue;
                var offer=Json.Deserialize<UpdateOffer>(Encoding.UTF8.GetString(Download(baseUrl+name,65536)));
                ValidateOffer(offer,current.version);
                if(offer.version!=version || !assets.OfType<Dictionary<string,object>>().Any(a=>Convert.ToString(a["name"])==offer.archive && Convert.ToString(a["browser_download_url"])==baseUrl+offer.archive && Convert.ToInt64(a["size"])==offer.bytes))continue;
                offer.url=baseUrl+offer.archive;offer.release_url="https://github.com/"+Repository+"/releases/tag/"+tag;
                if(best==null || VersionOf(best.version)<VersionOf(offer.version))best=offer;
            }
            return best;
        }
        public static void ValidateOffer(UpdateOffer offer,string current) {
            if(offer==null || offer.from_version!=current || VersionOf(offer.version)<=VersionOf(current) || !Regex.IsMatch(offer.archive??"",@"^Precog-Update-[0-9.]+-to-[0-9.]+\.zip$") || !Digest(offer.sha256) || !Digest(offer.manifest_sha256) || offer.bytes<=0 || offer.bytes>2L*1024*1024*1024)throw new InvalidDataException("Incompatible update offer.");
        }
        public static string DownloadAndStage(string root,UpdateOffer offer,Action<string> progress,CancellationToken cancel) {
            if(Environment.GetEnvironmentVariable("RECOMPLAUNCHER")=="1")throw new IOException("RecompLauncher manages updates for this installation.");
            ValidateOffer(offer,ReadManifest(Path.Combine(root,ManifestName)).version);
            string stage=Safe(root,StageName);
            if(Directory.Exists(stage))throw new IOException("An earlier update is staged. Restart the launcher to recover it.");
            Directory.CreateDirectory(stage);string archive=Path.Combine(stage,"update.zip");
            try {
                string expected="https://github.com/"+Repository+"/releases/download/";
                if(offer.url==null || !offer.url.StartsWith(expected,StringComparison.Ordinal))throw new InvalidDataException("Unexpected download URL.");
                ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
                var request=(HttpWebRequest)WebRequest.Create(offer.url);request.UserAgent="PrecogEditionLauncher/0.1.0";request.Timeout=15000;request.ReadWriteTimeout=15000;
                using(var response=request.GetResponse())using(var input=response.GetResponseStream())using(var output=new FileStream(archive,FileMode.CreateNew)) {
                    byte[] buffer=new byte[1024*1024];long count=0;int read;
                    while((read=input.Read(buffer,0,buffer.Length))>0) {cancel.ThrowIfCancellationRequested();count+=read;if(count>offer.bytes)throw new InvalidDataException("Update exceeds published size.");output.Write(buffer,0,read);progress("Downloading changed files: "+(100*count/offer.bytes)+"%");}
                    if(count!=offer.bytes)throw new InvalidDataException("Incomplete update download.");
                }
                Stage(root,archive,offer,cancel);
                return stage;
            } catch {if(!File.Exists(Path.Combine(stage,"transaction.json")))Directory.Delete(stage,true);throw;}
        }
        public static void Stage(string root,string archive,UpdateOffer offer,CancellationToken cancel) {
            var current=ReadManifest(Path.Combine(root,ManifestName));ValidateOffer(offer,current.version);
            if(new FileInfo(archive).Length!=offer.bytes || Hash(archive)!=offer.sha256)throw new InvalidDataException("Update archive checksum failed.");
            string stage=Safe(root,StageName),payload=Path.Combine(stage,"payload");Directory.CreateDirectory(payload);
            using(var zip=ZipFile.OpenRead(archive)) {
                var names=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                foreach(var e in zip.Entries)if(!names.Add(e.FullName) || !Owned(e.FullName))throw new InvalidDataException("Unexpected or duplicate update member.");
                var meta=zip.GetEntry(ManifestName);if(meta==null || meta.Length>8*1024*1024)throw new InvalidDataException("Missing target release manifest.");
                using(var input=meta.Open())using(var output=File.Create(Path.Combine(payload,ManifestName))) {
                    byte[] buffer=new byte[65536];int read;long count=0;
                    while((read=input.Read(buffer,0,buffer.Length))>0){count+=read;if(count>meta.Length)throw new InvalidDataException("Expanded manifest too large.");output.Write(buffer,0,read);}
                }
                if(Hash(Path.Combine(payload,ManifestName))!=offer.manifest_sha256)throw new InvalidDataException("Target manifest checksum failed.");
                var target=ReadManifest(Path.Combine(payload,ManifestName));if(target.version!=offer.version)throw new InvalidDataException("Target version mismatch.");
                var changed=target.files.Where(f=>!current.files.Any(old=>old.path==f.path && old.sha256==f.sha256)).ToArray();
                if(zip.Entries.Count!=changed.Length+1)throw new InvalidDataException("Delta does not match the installed release.");
                foreach(var file in changed) {
                    cancel.ThrowIfCancellationRequested();var entry=zip.GetEntry(file.path);
                    if(entry==null || entry.Length!=file.bytes)throw new InvalidDataException("Missing changed file: "+file.path);
                    string output=Safe(payload,file.path);Directory.CreateDirectory(Path.GetDirectoryName(output));
                    using(var input=entry.Open())using(var stream=File.Create(output)) {
                        byte[] buffer=new byte[1048576];long count=0;int read;
                        while((read=input.Read(buffer,0,buffer.Length))>0) {cancel.ThrowIfCancellationRequested();count+=read;if(count>file.bytes)throw new InvalidDataException("Expanded update too large.");stream.Write(buffer,0,read);}
                    }
                    if(Hash(output)!=file.sha256)throw new InvalidDataException("Changed file checksum failed: "+file.path);
                }
            }
            File.WriteAllText(Path.Combine(stage,"offer.json"),Json.Serialize(offer));
        }
        static void Replace(string source,string target) {
            Directory.CreateDirectory(Path.GetDirectoryName(target));string temp=target+".precog-pending-"+Guid.NewGuid().ToString("N");
            if(File.Exists(temp))throw new IOException("Pending file already exists: "+temp);
            File.Copy(source,temp);try {if(File.Exists(target))File.Replace(temp,target,null);else File.Move(temp,target);}finally {if(File.Exists(temp))File.Delete(temp);}
        }
        public static void Recover(string root) {
            string stage=Safe(root,StageName),journal=Path.Combine(stage,"transaction.json");
            if(!File.Exists(journal))return;
            if(new FileInfo(journal).Length>8*1024*1024)throw new IOException("Recovery journal too large.");
            var data=Json.Deserialize<UpdateJournal>(File.ReadAllText(journal));
            if(data==null || data.files==null || data.files.Count>5001)throw new IOException("Invalid update recovery journal.");
            foreach(var row in data.files) {
                if(!Owned(row.path) || !Digest(row.new_hash) || row.existed && !Digest(row.old_hash))throw new IOException("Invalid recovery record.");
                string target=Safe(root,row.path),backup=Safe(Path.Combine(stage,"backup"),row.path);
                if(File.Exists(target) && Hash(target)!=row.new_hash && (!row.existed || Hash(target)!=row.old_hash))throw new IOException("A file changed outside the update. Keep the backup: "+row.path);
                if(row.existed) {if(!File.Exists(backup)||Hash(backup)!=row.old_hash)throw new IOException("Update backup is incomplete.");Replace(backup,target);}
                else if(File.Exists(target))File.Delete(target);
            }
            File.Delete(journal);
        }
        public static void Finish(string root) {
            string stage=Safe(root,StageName);
            if(!Directory.Exists(stage))return;
            Recover(root);
            string next=Path.Combine(stage,"payload",ManifestName),previous=Path.Combine(stage,"backup",ManifestName);
            if(File.Exists(next) && File.Exists(previous) && Hash(next)==Hash(Safe(root,ManifestName))) {
                var current=ReadManifest(next);var old=ReadManifest(previous);
                foreach(var file in current.files)if(!File.Exists(Safe(root,file.path)) || Hash(Safe(root,file.path))!=file.sha256)throw new IOException("Keep update backup: installed verification failed.");
                // Only unchanged files owned by the previous manifest may be retired.
                foreach(var file in old.files.Where(f=>!current.files.Any(n=>n.path==f.path))) {
                    string path=Safe(root,file.path);if(File.Exists(path) && Hash(path)==file.sha256)File.Delete(path);
                }
                var known=new Dictionary<string,string>(StringComparer.Ordinal);
                foreach(var file in old.files)known["backup/"+file.path]=file.sha256;
                foreach(var file in current.files)known["payload/"+file.path]=file.sha256;
                known["backup/"+ManifestName]=Hash(previous);known["payload/"+ManifestName]=Hash(next);
                foreach(var item in known){string path=Safe(stage,item.Key);if(File.Exists(path)&&Hash(path)==item.Value)File.Delete(path);}
                // These files are generated only by the updater, not part of user data.
                foreach(string name in new[]{"offer.json","update.zip","previous-build-stamp.txt"}){string path=Safe(stage,name);if(File.Exists(path))File.Delete(path);}
                RemoveEmptyFolders(stage);
                if(!Directory.Exists(stage))return;
                // Unexpected/modified files are preserved separately, never recursively deleted.
                Directory.Move(stage,Safe(root,".precog-update-preserved-"+Guid.NewGuid().ToString("N")));return;
            }
            // Failed/recovered updates retain rollback evidence for diagnosis.
            Directory.Move(stage,Safe(root,".precog-update-backup-"+DateTime.UtcNow.ToString("yyyyMMddHHmmss")+"-"+Guid.NewGuid().ToString("N")));
        }
        static void RemoveEmptyFolders(string directory) {
            if((File.GetAttributes(directory)&FileAttributes.ReparsePoint)!=0)throw new IOException("Linked update folder.");
            foreach(string child in Directory.GetDirectories(directory))RemoveEmptyFolders(child);
            if(Directory.GetFileSystemEntries(directory).Length==0)Directory.Delete(directory);
        }
        public static void Apply(string root,Action guard) {
            string stage=Safe(root,StageName),payload=Path.Combine(stage,"payload");
            var current=ReadManifest(Path.Combine(root,ManifestName));var target=ReadManifest(Path.Combine(payload,ManifestName));
            var offer=Json.Deserialize<UpdateOffer>(File.ReadAllText(Path.Combine(stage,"offer.json")));ValidateOffer(offer,current.version);
            if(offer.version!=target.version || Hash(Path.Combine(payload,ManifestName))!=offer.manifest_sha256)throw new InvalidDataException("Staged release changed.");
            guard();var changed=target.files.Where(f=>!current.files.Any(old=>old.path==f.path && old.sha256==f.sha256)).ToList();
            foreach(var file in target.files) {
                string path=Safe(changed.Contains(file)?payload:root,file.path);
                if(!File.Exists(path)||new FileInfo(path).Length!=file.bytes||Hash(path)!=file.sha256)throw new IOException("Release file does not match: "+file.path);
            }
            // Finish retires unchanged obsolete program files only after successful installation.
            changed.Add(new ReleaseFile{path=ManifestName,sha256=offer.manifest_sha256,bytes=new FileInfo(Path.Combine(payload,ManifestName)).Length});
            var journal=new UpdateJournal{files=new List<UpdateRecord>()};
            foreach(var file in changed) {
                string path=Safe(root,file.path);bool exists=File.Exists(path);string hash=exists?Hash(path):null;
                var old=current.files.SingleOrDefault(f=>f.path==file.path);
                if(file.path!=ManifestName && exists && (old==null || old.sha256!=hash))throw new IOException("Locally modified file: "+file.path);
                if(exists) {string backup=Safe(Path.Combine(stage,"backup"),file.path);Directory.CreateDirectory(Path.GetDirectoryName(backup));File.Copy(path,backup);if(Hash(backup)!=hash)throw new IOException("Backup verification failed.");}
                journal.files.Add(new UpdateRecord{path=file.path,existed=exists,old_hash=hash,new_hash=file.sha256});
            }
            guard();string journalPath=Path.Combine(stage,"transaction.json");
            using(var stream=new FileStream(journalPath,FileMode.CreateNew)) {byte[] bytes=Encoding.UTF8.GetBytes(Json.Serialize(journal));stream.Write(bytes,0,bytes.Length);stream.Flush(true);}
            try {
                foreach(var file in changed) {guard();Replace(Safe(payload,file.path),Safe(root,file.path));}
                foreach(var file in target.files)if(Hash(Safe(root,file.path))!=file.sha256)throw new IOException("Post-update verification failed.");
                // Native Current() requires a prebuilt DLL strictly newer than its EXE and no old build stamp.
                string exe=Safe(root,"GameData/MinorityReport.exe"),dll=Safe(root,"GameData/MinorityReport.dll");
                File.SetLastWriteTimeUtc(dll,File.GetLastWriteTimeUtc(exe).AddSeconds(2));
                string stamp=Safe(root,"GameData/compiler/work/MinorityReport/built.txt");
                if(File.Exists(stamp))File.Move(stamp,Path.Combine(stage,"previous-build-stamp.txt"));
                File.Delete(journalPath);
            } catch {Recover(root);throw;}
        }
        public static string Quote(string text) {var result=new StringBuilder("\"");int slashes=0;foreach(char c in text){if(c=='\\'){slashes++;continue;}result.Append('\\',c=='"'?slashes*2+1:slashes);result.Append(c);slashes=0;}return result.Append('\\',slashes*2).Append('"').ToString();}
    }
}
