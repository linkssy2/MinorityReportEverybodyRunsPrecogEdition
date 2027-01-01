using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;

// Older .NET URI rules turn GitLab’s encoded file path into separate API path segments.
[assembly:System.Runtime.Versioning.TargetFramework(".NETFramework,Version=v4.5")]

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
        public string url; public string release_url; public string mirror;
    }
    public sealed class UpdateRecord { public string path; public bool existed; public string old_hash; public string new_hash; }
    public sealed class UpdateJournal { public List<UpdateRecord> files; }
    public static class ReleaseUpdate {
        public const string Repository = "https://gitlab.com/linkssy4/minority-report-everybody-runs-precog-edition";
        const string Feed = "https://gitlab.com/api/v4/projects/90893316/releases?per_page=30";
        public static bool Managed { get { return Environment.GetEnvironmentVariable("RECOMPLAUNCHER")=="1" || !String.IsNullOrEmpty(Environment.GetEnvironmentVariable("RECOMPLAUNCHER_DATA")); } }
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
        internal static bool AssetUrl(string url,string version,string name) {
            return url!=null && Regex.IsMatch(url,@"\A"+Regex.Escape(Repository)+@"/-/raw/[0-9a-f]{40}/v"+Regex.Escape(version+"/"+name)+@"(?:\?inline=false)?\z");
        }
        const string GitHub = "https://github.com/linkssy2/MinorityReportEverybodyRunsPrecogEdition";
        const string GitHubFeed = "https://api.github.com/repos/linkssy2/MinorityReportEverybodyRunsPrecogEdition/releases?per_page=30";
        const string ProjectApi = "https://gitlab.com/api/v4/projects/90893316";
        static readonly Dictionary<bool,DateTimeOffset> Retry = new Dictionary<bool,DateTimeOffset>();
        static bool AssetUrl(string url,string version,string name,bool hub) {
            return hub ? url==GitHub+"/releases/download/v"+version+"/"+name : AssetUrl(url,version,name);
        }
        static HttpWebResponse Open(string url,string method="GET") {
            ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
            bool hub=url.StartsWith(GitHub+"/",StringComparison.Ordinal) || url==GitHubFeed;
            DateTimeOffset until;
            lock(Retry)if(Retry.TryGetValue(hub,out until) && until>DateTimeOffset.UtcNow)throw new WebException("Rate limited. Retry later.");
            for(int hop=0;hop<=1;hop++) {
                var request=(HttpWebRequest)WebRequest.Create(url);
                request.Method=method;request.UserAgent="PrecogEditionLauncher/0.1.5";
                request.Timeout=10000;request.ReadWriteTimeout=15000;request.AllowAutoRedirect=false;
                HttpWebResponse response;
                try {response=(HttpWebResponse)request.GetResponse();}
                catch(WebException e) {
                    if(e.Response!=null)using(var error=e.Response) {
                        string after=error.Headers["Retry-After"];int seconds;
                        if(Int32.TryParse(after,out seconds) && seconds>0)until=DateTimeOffset.UtcNow.AddSeconds(seconds);
                        else if(!DateTimeOffset.TryParse(after,CultureInfo.InvariantCulture,DateTimeStyles.AssumeUniversal,out until))throw;
                        lock(Retry)Retry[hub]=until;
                    }
                    throw;
                }
                if(response.StatusCode==HttpStatusCode.OK && response.ResponseUri.AbsoluteUri==url)return response;
                var next=response.Headers["Location"];
                int status=(int)response.StatusCode;
                response.Close();
                if(hop!=0 || !url.StartsWith(GitHub+"/releases/download/",StringComparison.Ordinal) ||
                        status<301 || status>308 || next==null ||
                        !next.StartsWith("https://release-assets.githubusercontent.com/",StringComparison.Ordinal))break;
                url=next;
            }
            throw new InvalidDataException("Unexpected release response.");
        }
        static byte[] Download(string url,long limit) {
            using(var response=Open(url))using(var input=response.GetResponseStream())using(var output=new MemoryStream()) {
                byte[] buffer=new byte[65536];int read;
                while((read=input.Read(buffer,0,buffer.Length))>0) {if(output.Length+read>limit)throw new InvalidDataException("Release metadata exceeds size limit.");output.Write(buffer,0,read);}
                return output.ToArray();
            }
        }
        static bool Page(string url) {
            try {using(var response=Open(url,"HEAD"))return true;}
            catch(WebException){return false;}
            catch(InvalidDataException){return false;}
            catch(IOException){return false;}
        }
        public static string Partial {get;private set;}
        public static UpdateOffer Check(string root) {
            if(Managed)return null;
            return Both(ReadManifest(Path.Combine(root,ManifestName)).version,Download,Page);
        }
        internal static UpdateOffer Both(string current,Func<string,long,byte[]> fetch,Func<string,bool> page) {
            Partial="";
            if(Managed)return null;
            var jobs=new[]{false,true}.Select(hub=>Task.Run(()=>{
                try {
                    var input=fetch(hub?GitHubFeed:Feed,4*1024*1024);
                    return Tuple.Create(true,Select(current,input,fetch,hub));
                } catch(WebException){} catch(IOException){} catch(ArgumentException){} catch(InvalidOperationException){}
                return Tuple.Create(false,(UpdateOffer)null);
            })).ToArray();
            Task.WaitAll(jobs);
            if(!jobs.Any(j=>j.Result.Item1))throw new IOException("Check unavailable. Retry later.");
            if(!jobs[0].Result.Item1)Partial=" GitLab unavailable.";
            if(!jobs[1].Result.Item1)Partial=" GitHub unavailable.";
            var offers=jobs.Select(j=>j.Result.Item2).Where(o=>o!=null)
                .OrderByDescending(o=>VersionOf(o.version)).ThenByDescending(o=>o.archive!=null).ToArray();
            if(offers.Length==0)return null;
            var best=offers[0];
            bool same=offers.Length==2 && offers[1].version==best.version && offers[1].archive==best.archive;
            if(same) {
                var other=offers[1];
                if(best.sha256!=other.sha256 || best.bytes!=other.bytes || best.manifest_sha256!=other.manifest_sha256)
                    throw new InvalidDataException("Release identities conflict. Retry later.");
                if(best.archive!=null)best.mirror=other.url;
            }
            if(best.archive==null && !page(best.release_url)) {
                if(!same || !page(offers[1].release_url))throw new IOException("Release page unavailable. Retry later.");
                Partial=" Primary release page unavailable.";
                return offers[1];
            }
            return best;
        }
        static Dictionary<string,object> Asset(object[] links,string version,string name,bool hub) {
            var matches=links.OfType<Dictionary<string,object>>().Where(a=>a.ContainsKey("name") && Equals(a["name"],name)).ToArray();
            string key=hub?"browser_download_url":"url";
            if(matches.Length!=1 || !matches[0].ContainsKey(key))return null;
            var item=matches[0];
            if(hub && (!item.ContainsKey("state") || !Equals(item["state"],"uploaded")))return null;
            return AssetUrl(item[key] as string,version,name,hub)?item:null;
        }
        static void VerifyAsset(UpdateOffer offer,Dictionary<string,object> file,string name,bool hub,Func<string,long,byte[]> fetch) {
            string digest;long size;
            if(hub) {
                var hash=file.ContainsKey("digest")?file["digest"] as string:null;
                if(!Regex.IsMatch(hash??"",@"\Asha256:[0-9a-f]{64}\z") || !file.ContainsKey("size") ||
                        !(file["size"] is int || file["size"] is long))throw new InvalidDataException("Missing GitHub checksum or size.");
                digest=hash.Substring(7);size=Convert.ToInt64(file["size"]);
            } else {
                string commit=offer.url.Substring((Repository+"/-/raw/").Length,40);
                string url=ProjectApi+"/repository/files/v"+offer.version+"%2F"+name+"/raw?ref="+commit+"&lfs=false";
                string pointer=Encoding.ASCII.GetString(fetch(url,1024));
                var match=Regex.Match(pointer,@"\Aversion https://git-lfs\.github\.com/spec/v1\noid sha256:([0-9a-f]{64})\nsize ([1-9][0-9]{0,9})\n\z");
                if(!match.Success)throw new InvalidDataException("Invalid Git LFS identity.");
                digest=match.Groups[1].Value;size=Int64.Parse(match.Groups[2].Value,CultureInfo.InvariantCulture);
            }
            if(size<=0 || size>2L*1024*1024*1024 || offer.archive!=null && (size!=offer.bytes || digest!=offer.sha256))
                throw new InvalidDataException("Release metadata does not match the update.");
            offer.bytes=size;offer.sha256=digest;
        }
        internal static UpdateOffer Select(string current,byte[] feed,Func<string,long,byte[]> fetch,bool hub=false) {
            var parser=new JavaScriptSerializer{MaxJsonLength=4*1024*1024};
            var releases=parser.DeserializeObject(Encoding.UTF8.GetString(feed)) as object[];
            if(releases==null)throw new IOException("Unexpected release response.");
            UpdateOffer best=null;
            Dictionary<string,object> chosen=null;
            string descriptor=null,filename=null;
            foreach(var release in releases.OfType<Dictionary<string,object>>()) {
                var time=hub?"published_at":"released_at";
                if(!new[]{"tag_name",time,"assets"}.All(release.ContainsKey)
                        || new[]{"draft","prerelease","upcoming_release"}.Any(k=>release.ContainsKey(k) && !Equals(release[k],false)))continue;
                string tag=release["tag_name"] as string, stamp=release[time] as string;
                DateTimeOffset published;
                if(!Regex.IsMatch(tag??"",@"\Av[0-9]{1,4}\.[0-9]{1,4}\.[0-9]{1,4}\z")
                        || !Regex.IsMatch(stamp??"",@"(?:Z|[+-][0-9]{2}:[0-9]{2})\z")
                        || !DateTimeOffset.TryParse(stamp,CultureInfo.InvariantCulture,DateTimeStyles.None,out published)
                        || published>DateTimeOffset.UtcNow)continue;
                string version=tag.Substring(1),page=(hub?GitHub+"/releases/tag/":Repository+"/-/releases/")+tag;
                if(VersionOf(version)<=VersionOf(current) || best!=null && VersionOf(version)<=VersionOf(best.version))continue;
                object[] files;
                if(hub) {
                    if(!new[]{"draft","prerelease","html_url"}.All(release.ContainsKey) || !Equals(release["html_url"],page))continue;
                    files=release["assets"] as object[];
                } else {
                    if(!release.ContainsKey("_links") || !release.ContainsKey("upcoming_release"))continue;
                    var links=release["_links"] as Dictionary<string,object>;
                    var assets=release["assets"] as Dictionary<string,object>;
                    if(links==null || !links.ContainsKey("self") || !Equals(links["self"],page) || assets==null || !assets.ContainsKey("links"))continue;
                    files=assets["links"] as object[];
                }
                if(files==null)continue;
                string key=hub?"browser_download_url":"url";
                string archive="Precog-Update-"+current+"-to-"+version+".zip";
                var meta=Asset(files,version,"precog-update-from-"+current+".json",hub);
                var file=Asset(files,version,archive,hub);
                string desc=meta!=null?(string)meta[key]:null;
                string url=file!=null?(string)file[key]:null;
                if(desc==null || url==null || desc.Substring(0,desc.LastIndexOf('/'))!=url.Substring(0,url.LastIndexOf('/'))) {
                    archive="Minority-Report-Everybody-Runs-Precog-Edition-"+version+"-Windows-x64.zip";
                    file=Asset(files,version,archive,hub);
                    if(file==null)continue;
                    desc=null;url=(string)file[key];
                }
                descriptor=desc;chosen=file;filename=archive;
                best=new UpdateOffer{version=version,release_url=page,url=url};
            }
            if(best==null)return null;
            if(descriptor!=null) {
                var offer=parser.Deserialize<UpdateOffer>(Encoding.UTF8.GetString(fetch(descriptor,65536)));
                ValidateOffer(offer,current);
                if(offer.version!=best.version || offer.archive!=filename)throw new InvalidDataException("Unexpected update version.");
                offer.url=best.url;offer.release_url=best.release_url;offer.mirror=null;
                best=offer;
            }
            VerifyAsset(best,chosen,filename,hub,fetch);
            return best;
        }

        public static void ValidateOffer(UpdateOffer offer,string current) {
            if(offer==null || offer.from_version!=current || VersionOf(offer.version)<=VersionOf(current) || !Regex.IsMatch(offer.archive??"",@"^Precog-Update-[0-9.]+-to-[0-9.]+\.zip$") || !Digest(offer.sha256) || !Digest(offer.manifest_sha256) || offer.bytes<=0 || offer.bytes>2L*1024*1024*1024)throw new InvalidDataException("Incompatible update offer.");
        }
        static void Transfer(string url,string archive,UpdateOffer offer,Action<string> progress,CancellationToken cancel) {
            using(var response=Open(url))using(var input=response.GetResponseStream())using(var output=new FileStream(archive,FileMode.CreateNew)) {
                if(response.ContentLength>=0 && response.ContentLength!=offer.bytes)throw new InvalidDataException("Update size differs from the release descriptor.");
                byte[] buffer=new byte[1024*1024];long count=0;
                for(;;) {
                    cancel.ThrowIfCancellationRequested();
                    int read;
                    try {read=input.Read(buffer,0,buffer.Length);}
                    catch(IOException e){throw new WebException("Download interrupted.",e);}
                    if(read==0)break;
                    count+=read;
                    if(count>offer.bytes)throw new InvalidDataException("Update exceeds published size.");
                    output.Write(buffer,0,read);
                    progress("Downloading changed files: "+(100*count/offer.bytes)+"%");
                }
                if(count!=offer.bytes)throw new WebException("Incomplete update download.");
            }
        }
        internal static void TransferOnce(UpdateOffer offer,string archive,Action<string> transfer) {
            bool hub=AssetUrl(offer.url,offer.version,offer.archive,true);
            if(!AssetUrl(offer.url,offer.version,offer.archive,hub) ||
                    offer.mirror!=null && !AssetUrl(offer.mirror,offer.version,offer.archive,!hub))
                throw new InvalidDataException("Unexpected download URL.");
            try {transfer(offer.url);}
            catch(WebException) {
                if(offer.mirror==null)throw;
                File.Delete(archive);
                transfer(offer.mirror);
            }
        }
        public static string DownloadAndStage(string root,UpdateOffer offer,Action<string> progress,CancellationToken cancel) {
            if(Managed)throw new IOException("RecompLauncher manages updates for this installation.");
            ValidateOffer(offer,ReadManifest(Path.Combine(root,ManifestName)).version);
            string stage=Safe(root,StageName);
            if(Directory.Exists(stage))throw new IOException("An earlier update is staged. Restart the launcher to recover it.");
            Directory.CreateDirectory(stage);string archive=Path.Combine(stage,"update.zip");
            try {
                TransferOnce(offer,archive,url=>{cancel.ThrowIfCancellationRequested();Transfer(url,archive,offer,progress,cancel);});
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
