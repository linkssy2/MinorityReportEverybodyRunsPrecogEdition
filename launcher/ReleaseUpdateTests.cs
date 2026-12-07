using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Collections.Generic;
using System.Threading;
using System.Web.Script.Serialization;
using PrecogEdition;
static class ReleaseUpdateTests {
    static readonly JavaScriptSerializer Json=new JavaScriptSerializer();
    static void Check(bool ok,string message){if(!ok)throw new Exception(message);}
    static void Reject(Action action){try{action();}catch(InvalidDataException){return;}catch(IOException){return;}catch(ArgumentException){return;}throw new Exception("Unsafe update accepted");}
    static ReleaseManifest Manifest(string root,string version){
        var m=new ReleaseManifest{format=1,product=ReleaseUpdate.Product,version=version,game_xbe_sha1="3ebd5be4c69767b9c3e690d0483faca4d5efa36f",build_passed=true,windows_startup_passed=true,files=new List<ReleaseFile>()};
        foreach(string name in new[]{"Play Precog Edition.exe","Precog Edition Launcher.exe","GameData/Precog Update.exe","GameData/MinorityReport.exe","GameData/MinorityReport.dll"}){
            string path=Path.Combine(root,name);Directory.CreateDirectory(Path.GetDirectoryName(path));File.WriteAllText(path,name+version);
            m.files.Add(new ReleaseFile{path=name,bytes=new FileInfo(path).Length,sha256=ReleaseUpdate.Hash(path)});
        }
        m.verified_exe_sha256=m.files.Single(f=>f.path=="GameData/MinorityReport.exe").sha256;m.verified_dll_sha256=m.files.Single(f=>f.path=="GameData/MinorityReport.dll").sha256;
        File.WriteAllText(Path.Combine(root,ReleaseUpdate.ManifestName),Json.Serialize(m));return m;
    }
    public static void Run(string fixture){
        foreach(string bad in new[]{"../escape","GameData/../escape","/escape","GameData/CON","GameData/foo:bar","GameData/foo\\bar"})Reject(()=>ReleaseUpdate.Safe(fixture,bad));
        Check(ReleaseUpdate.Owned("GameData/d3dcompiler_47.dll"),"Packaged shader compiler is update-owned");
        Check(!ReleaseUpdate.Owned("GameData/arbitrary.dll"),"Other DLLs remain excluded");
        foreach(string name in new[]{"assets/game.iso","GameData/hdd/save","GameData/settings.toml","GameData/textures/replacement/a.dds"})Check(!ReleaseUpdate.Owned(name),"User data is not update-owned");
        string target=Path.Combine(fixture,"update-target");var next=Manifest(target,"0.2.0");
        string zip=Path.Combine(fixture,"delta.zip");using(var archive=ZipFile.Open(zip,ZipArchiveMode.Create)){
            foreach(var row in next.files)archive.CreateEntryFromFile(Path.Combine(target,row.path),row.path);
            archive.CreateEntryFromFile(Path.Combine(target,ReleaseUpdate.ManifestName),ReleaseUpdate.ManifestName);
        }
        var offer=new UpdateOffer{from_version="0.1.0",version="0.2.0",archive="Precog-Update-0.1.0-to-0.2.0.zip",sha256=ReleaseUpdate.Hash(zip),bytes=new FileInfo(zip).Length,manifest_sha256=ReleaseUpdate.Hash(Path.Combine(target,ReleaseUpdate.ManifestName))};
        next.windows_startup_passed=false;Reject(()=>ReleaseUpdate.Validate(next));next.windows_startup_passed=true;
        for(int scenario=0;scenario<5;scenario++){
            string root=Path.Combine(fixture,"update-case-"+scenario);var old=Manifest(root,"0.1.0");
            Directory.CreateDirectory(Path.Combine(root,"assets"));File.WriteAllText(Path.Combine(root,"assets/game.iso"),"untouched");
            File.WriteAllText(Path.Combine(root,"GameData/settings.toml"),"untouched");
            string retired=Path.Combine(root,"GameData/compiler/obsolete.txt");
            if(scenario>=3) {
                Directory.CreateDirectory(Path.GetDirectoryName(retired));File.WriteAllText(retired,"old managed file");
                old.files.Add(new ReleaseFile{path="GameData/compiler/obsolete.txt",bytes=new FileInfo(retired).Length,sha256=ReleaseUpdate.Hash(retired)});
                File.WriteAllText(Path.Combine(root,ReleaseUpdate.ManifestName),Json.Serialize(old));
            }
            if(scenario==0){var invalid=new UpdateOffer{from_version=offer.from_version,version=offer.version,archive=offer.archive,sha256=new string('0',64),bytes=offer.bytes,manifest_sha256=offer.manifest_sha256};Reject(()=>ReleaseUpdate.Stage(root,zip,invalid,CancellationToken.None));continue;}
            ReleaseUpdate.Stage(root,zip,offer,CancellationToken.None);
            if(scenario==4){File.WriteAllText(retired,"user modification");File.WriteAllText(Path.Combine(root,".precog-update/keep-user.txt"),"keep");}
            if(scenario==1){File.AppendAllText(Path.Combine(root,"GameData/MinorityReport.dll"),"modified");Reject(()=>ReleaseUpdate.Apply(root,()=>{}));Check(ReleaseUpdate.ReadManifest(Path.Combine(root,ReleaseUpdate.ManifestName)).version=="0.1.0","Modified baseline rejected");continue;}
            if(scenario==2){int calls=0;Reject(()=>ReleaseUpdate.Apply(root,()=>{if(++calls==5)throw new IOException("Injected interruption after first replacement");}));
                foreach(var row in old.files)Check(ReleaseUpdate.Hash(Path.Combine(root,row.path))==row.sha256,"Rollback restores old bytes");
                Check(ReleaseUpdate.ReadManifest(Path.Combine(root,ReleaseUpdate.ManifestName)).version=="0.1.0","Rollback version");
            }else{
                ReleaseUpdate.Apply(root,()=>{});foreach(var row in next.files)Check(ReleaseUpdate.Hash(Path.Combine(root,row.path))==row.sha256,"Applied hashes");
                Check(File.GetLastWriteTimeUtc(Path.Combine(root,"GameData/MinorityReport.dll"))>File.GetLastWriteTimeUtc(Path.Combine(root,"GameData/MinorityReport.exe")),"No repreparation timestamp");
            }
            ReleaseUpdate.Finish(root);Check(!Directory.Exists(Path.Combine(root,".precog-update")),"Future update unblocked");
            if(scenario>=3)Check(Directory.GetDirectories(root,".precog-update-backup-*").Length==0,"Successful update retained an old version");
            if(scenario==3)Check(!File.Exists(retired),"Removed managed file retained");
            if(scenario==4){Check(File.ReadAllText(retired)=="user modification","Modified retired file removed");Check(File.ReadAllText(Path.Combine(Directory.GetDirectories(root,".precog-update-preserved-*").Single(),"keep-user.txt"))=="keep","Unknown staged file removed");}
            Check(File.ReadAllText(Path.Combine(root,"assets/game.iso"))=="untouched"&&File.ReadAllText(Path.Combine(root,"GameData/settings.toml"))=="untouched","User data preserved");
        }
        Console.WriteLine("PASS updates: path/hash/build gates; rollback on failure; successful cleanup, retired managed files, modified/unknown-file preservation, future recovery and prebuilt freshness.");
    }
}
