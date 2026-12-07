using System;
using System.IO;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using PrecogEdition;

static class HdPackTests {
    static void Check(bool value, string message) { if (!value) throw new Exception(message); }
    static void Fails(Action action, string message) { try { action(); } catch (IOException) { return; } catch (InvalidDataException) { return; } catch (OperationCanceledException) { return; } throw new Exception(message); }
    static string Hash(byte[] bytes) { using(var hash=SHA256.Create()) return BitConverter.ToString(hash.ComputeHash(bytes)).Replace("-", "").ToLowerInvariant(); }
    static void Entry(ZipArchive zip, string name, byte[] bytes) { using(var stream=zip.CreateEntry(name).Open()) stream.Write(bytes,0,bytes.Length); }
    static void Pack(string path, bool corrupt=false, bool traversal=false) {
        byte[] dds=new byte[132]; BitConverter.GetBytes(0x20534444).CopyTo(dds,0); BitConverter.GetBytes(124).CopyTo(dds,4);
        byte[] manifest=Encoding.UTF8.GetBytes("{\"inventory_sha256\":\"70302b86a56d75d4f927fdc05fd3b26347d054b4f1ee5ab2285c810782f93345\"}");
        string texture="textures/replacement/precog-hd/1x1_0123456789abcdef_12.dds", meta="textures/replacement/precog-hd/manifest.json", font="textures/replacement/menus/256x256_82e978aa633dd490_12.dds";
        using(var zip=ZipFile.Open(path,ZipArchiveMode.Create)) {
            Entry(zip,texture,dds); Entry(zip,meta,manifest); Entry(zip,font,dds);
            Entry(zip,"SHA256SUMS.txt",Encoding.UTF8.GetBytes((corrupt?new string('0',64):Hash(dds))+"  "+texture+"\n"+Hash(manifest)+"  "+meta+"\n"+Hash(dds)+"  "+font+"\n"));
            if(traversal)Entry(zip,"textures/replacement/../../escape",dds);
        }
    }
    public static void Run(string root) {
        string zip=Path.Combine(root,"good.zip"), bad=Path.Combine(root,"bad.zip"), traversal=Path.Combine(root,"traversal.zip");
        Pack(zip); Pack(bad,true); Pack(traversal,false,true);
        string current=Path.Combine(root,"textures","replacement");Directory.CreateDirectory(Path.Combine(current,"menus"));
        string font=Path.Combine(current,"menus","256x256_82e978aa633dd490_12.dds");File.WriteAllText(font,"new clean menu font");
        File.WriteAllText(Path.Combine(current,"unrelated.txt"),"preserve");
        File.WriteAllText(Path.Combine(root,"settings.toml"),"unchanged settings");
        Action guard=()=>{};Action<string> progress=message=>{};
        Fails(()=>HdPack.Install(root,bad,progress,CancellationToken.None,guard),"Corrupt hash accepted");
        Check(File.ReadAllText(font)=="new clean menu font","Invalid ZIP changed current pack");
        Fails(()=>HdPack.Install(root,traversal,progress,CancellationToken.None,guard),"Traversal accepted");
        Check(!File.Exists(Path.Combine(root,"escape")),"Traversal escaped");
        var cancel=new CancellationTokenSource();cancel.Cancel();
        Fails(()=>HdPack.Install(root,zip,progress,cancel.Token,guard),"Cancellation ignored");
        int calls=0;
        Fails(()=>HdPack.Install(root,zip,progress,CancellationToken.None,()=>{if(++calls==2)throw new IOException("Game started");}),"Running game guard ignored");
        string backup=HdPack.Install(root,zip,progress,CancellationToken.None,guard);
        Check(Directory.Exists(backup),"No retained backup");
        Check(File.ReadAllText(font)=="new clean menu font","Old ZIP downgraded font");
        Check(File.ReadAllText(Path.Combine(current,"unrelated.txt"))=="preserve","Unrelated pack lost");
        Check(File.ReadAllText(Path.Combine(root,"settings.toml"))=="unchanged settings","Settings changed");
        string stage=Path.Combine(root,"textures",".precog-stage-"+Guid.NewGuid().ToString("N"));Directory.CreateDirectory(stage);
        string held=Path.Combine(stage,"locked.bin");File.WriteAllText(held,"locked");
        using(var locked=new FileStream(held,FileMode.Open,FileAccess.Read,FileShare.None))
            Fails(()=>HdPack.Commit(root,stage,guard),"Locked stage should fail activation");
        Check(File.ReadAllText(font)=="new clean menu font","Failed activation did not restore old pack");
        string interrupted=Path.Combine(root,"textures","precog-backup-"+Guid.NewGuid().ToString("N"));
        Directory.Move(current,interrupted);
        File.WriteAllLines(Path.Combine(root,"textures","precog-install.pending"),new[]{Path.GetFileName(stage),Path.GetFileName(interrupted)});
        HdPack.Recover(root);Check(File.ReadAllText(font)=="new clean menu font","Interrupted swap recovery failed");
        Console.WriteLine("PASS HD installer: SHA-256 rejection, traversal rejection, cancellation, running-game guard, font/unrelated/settings preservation, retained backup, activation rollback, interrupted-swap recovery.");
    }
}
