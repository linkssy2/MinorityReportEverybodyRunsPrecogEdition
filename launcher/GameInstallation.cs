using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Threading;

namespace PrecogEdition {
    public static class GameInstallation {
        const string XbeHash="3ebd5be4c69767b9c3e690d0483faca4d5efa36f";
        static string Receipt(string root) { return Path.Combine(root,"cache","launcher-install-v1.txt"); }
        // Native game/helper loading prefers the compiler beside the executable.
        static string ShaderCompiler(string root) {
            string bundled=Path.Combine(root,"d3dcompiler_47.dll");
            return File.Exists(bundled)?bundled:Path.Combine(Environment.SystemDirectory,"d3dcompiler_47.dll");
        }
        static string Hash(string path) { using(var sha=SHA1.Create())using(var file=File.OpenRead(path))return BitConverter.ToString(sha.ComputeHash(file)).Replace("-","").ToLowerInvariant(); }
        static string Source(string root) {
            string assets=Path.Combine(Directory.GetParent(Path.GetFullPath(root)).FullName,"assets");
            if(!Directory.Exists(assets))throw new IOException("Put your supported Xbox ISO in the assets folder beside the launcher.");
            string xbe=Path.Combine(assets,"default.xbe");if(File.Exists(xbe))return xbe;
            var images=Directory.GetFiles(assets).Where(p=>Path.GetExtension(p).Equals(".iso",StringComparison.OrdinalIgnoreCase)).ToArray();
            if(images.Length!=1)throw new IOException(images.Length==0 ? "Put your supported Xbox ISO in the assets folder beside the launcher." : "Keep one Xbox ISO in assets for installation, then retry.");
            return images[0];
        }
        public static bool NeedsSource(string root) {
            string assets=Path.Combine(Directory.GetParent(Path.GetFullPath(root)).FullName,"assets");
            return !Directory.Exists(assets) || (!File.Exists(Path.Combine(assets,"default.xbe")) && !Directory.GetFiles(assets).Any(p=>Path.GetExtension(p).Equals(".iso",StringComparison.OrdinalIgnoreCase)));
        }
        public static void ImportIso(string root,string selected,Action<string> progress,CancellationToken cancel) {
            if(!NeedsSource(root))throw new IOException("A game source is already in assets. Installation will not overwrite it.");
            if(!Path.GetExtension(selected).Equals(".iso",StringComparison.OrdinalIgnoreCase))throw new InvalidDataException("Select an Xbox ISO (.iso).");
            progress("Verifying selected Xbox ISO…");cancel.ThrowIfCancellationRequested();ValidateSource(selected);
            string assets=Path.Combine(Directory.GetParent(Path.GetFullPath(root)).FullName,"assets");Directory.CreateDirectory(assets);
            string destination=Path.Combine(assets,Path.GetFileName(selected));
            string temporary=Path.Combine(assets,".precog-import-"+Guid.NewGuid().ToString("N")+".tmp");
            try {
                using(var input=new FileStream(selected,FileMode.Open,FileAccess.Read,FileShare.Read))
                using(var output=new FileStream(temporary,FileMode.CreateNew,FileAccess.Write,FileShare.None)) {
                    byte[] buffer=new byte[4*1024*1024];long copied=0,last=-1;int count;
                    while((count=input.Read(buffer,0,buffer.Length))>0) {
                        cancel.ThrowIfCancellationRequested();output.Write(buffer,0,count);copied+=count;
                        long percent=copied*100/input.Length;if(percent!=last){progress("Copying ISO to assets: "+percent+"%");last=percent;}
                    }
                    output.Flush(true);
                }
                cancel.ThrowIfCancellationRequested();ValidateSource(temporary);
                File.Move(temporary,destination);
            }finally{if(File.Exists(temporary))File.Delete(temporary);}
        }
        static string State(string root) {
            var paths=new List<string>{Source(root),Path.Combine(root,"MinorityReport.exe"),Path.Combine(root,"MinorityReport.dll"),Path.Combine(root,"Precog Shader Prep.exe"),ShaderCompiler(root)};
            paths.AddRange(Directory.GetFiles(Path.Combine(root,"shader-sources"),"*.hlsl").OrderBy(p=>p,StringComparer.Ordinal));
            return string.Join("\n",paths.Select(p=>{var f=new FileInfo(p);return f.FullName.ToUpperInvariant()+"|"+f.Length+"|"+f.LastWriteTimeUtc.Ticks;}));
        }
        public static bool Ready(string root) {
            try {return File.ReadAllText(Receipt(root))==State(root) && File.ReadAllText(Path.Combine(root,"cache","shader-install-v1.txt")).Trim()==ShaderIdentity(root);}
            catch(IOException){return false;}catch(UnauthorizedAccessException){return false;}
        }
        static string ShaderIdentity(string root) {return "v1:"+Hash(Path.Combine(root,"Precog Shader Prep.exe"))+":"+Hash(ShaderCompiler(root));}
        static byte[] Read(FileStream file,long offset,int count) {
            if(offset<0 || count<0 || offset>file.Length-count)throw new InvalidDataException("Truncated Xbox image.");
            file.Position=offset;var bytes=new byte[count];int at=0;
            while(at<count){int got=file.Read(bytes,at,count-at);if(got==0)throw new EndOfStreamException();at+=got;}return bytes;
        }
        // Same XDVDFS partition offsets and entry layout as sdk/runtime/kernel/disc.cpp.
        public static byte[] ReadDiscXbe(string path) {
            using(var file=File.OpenRead(path))foreach(long partition in new long[]{0,0x18300000}) {
                if(file.Length<partition+65536+2048)continue;
                var volume=Read(file,partition+65536,2048);
                if(Encoding.ASCII.GetString(volume,0,20)!="MICROSOFT*XBOX*MEDIA" || Encoding.ASCII.GetString(volume,0x7ec,20)!="MICROSOFT*XBOX*MEDIA")continue;
                uint size=BitConverter.ToUInt32(volume,24);if(size<14 || size>16*1024*1024)throw new InvalidDataException("Invalid Xbox root directory.");
                var table=Read(file,partition+(long)BitConverter.ToUInt32(volume,20)*2048,(int)size);
                var pending=new Stack<int>();var seen=new HashSet<int>();pending.Push(0);
                while(pending.Count>0) {
                    int at=pending.Pop();if(!seen.Add(at))throw new InvalidDataException("Cyclic Xbox directory.");
                    if(at<0 || at>table.Length-14)throw new InvalidDataException("Invalid Xbox directory offset.");
                    int left=BitConverter.ToUInt16(table,at),right=BitConverter.ToUInt16(table,at+2);if(left==65535)continue;
                    int length=table[at+13];if(at+14+length>table.Length)throw new InvalidDataException("Invalid Xbox filename.");
                    if(left!=0)pending.Push(left*4);if(right!=0)pending.Push(right*4);
                    if((table[at+12]&16)==0 && Encoding.ASCII.GetString(table,at+14,length).Equals("default.xbe",StringComparison.OrdinalIgnoreCase)) {
                        uint bytes=BitConverter.ToUInt32(table,at+8);if(bytes==0 || bytes>64*1024*1024)throw new InvalidDataException("Invalid Xbox executable size.");
                        return Read(file,partition+(long)BitConverter.ToUInt32(table,at+4)*2048,(int)bytes);
                    }
                }
            }
            throw new InvalidDataException("No default.xbe found in this Xbox ISO.");
        }
        public static void ValidateSource(string source) {
            byte[] bytes;
            if(Path.GetExtension(source).Equals(".xbe",StringComparison.OrdinalIgnoreCase)) {
                if(new FileInfo(source).Length>64*1024*1024)throw new InvalidDataException("Invalid Xbox executable size.");
                bytes=File.ReadAllBytes(source);
            } else bytes=ReadDiscXbe(source);
            using(var sha=SHA1.Create())if(BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-","").ToLowerInvariant()!=XbeHash)
                throw new InvalidDataException("This disc is not the supported Minority Report revision. Installation was not completed.");
        }
        static void AtomicText(string path,string value) {
            string temp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
            try {File.WriteAllText(temp,value,new UTF8Encoding(false));if(File.Exists(path))File.Replace(temp,path,null);else File.Move(temp,path);}
            finally{if(File.Exists(temp))File.Delete(temp);}
        }
        public static void Install(string root,Action<string> progress,CancellationToken cancel,string selectedIso=null) {
            using(var gate=new Mutex(false,"Local\\MinorityReportPrecogLaunchGate")) {
                bool acquired;try{acquired=gate.WaitOne(0);}catch(AbandonedMutexException){acquired=true;}
                if(!acquired)throw new IOException("Another launch or installation is active.");
                try {
                    if(Launcher.GameRunning())throw new IOException("Close the game before installing.");
                    string missing=Launcher.MissingBuild(root);if(missing!=null)throw new IOException(missing);
                    if(selectedIso!=null)ImportIso(root,selectedIso,progress,cancel);
                    progress("Verifying your Xbox game…");cancel.ThrowIfCancellationRequested();
                    string initial=State(root);ValidateSource(Source(root));cancel.ThrowIfCancellationRequested();
                    Directory.CreateDirectory(Path.Combine(root,"cache"));Directory.CreateDirectory(Path.Combine(root,"logs"));
                    // Invalidate readiness before preparing. Failure/cancel always remains retryable.
                    if(File.Exists(Receipt(root)))File.Delete(Receipt(root));
                    string nativeReceipt=Path.Combine(root,"cache","shader-install-v1.txt");
                    if(File.Exists(nativeReceipt))File.Delete(nativeReceipt);
                    progress("Preparing shaders…");
                    var start=new ProcessStartInfo(Path.Combine(root,"Precog Shader Prep.exe"),ReleaseUpdate.Quote(root)){WorkingDirectory=root,UseShellExecute=false,CreateNoWindow=true,RedirectStandardOutput=true,RedirectStandardError=true};
                    using(var log=new StreamWriter(Path.Combine(root,"logs","launcher-install.log"),false))
                    using(var process=Process.Start(start)) {
                        if(process==null)throw new IOException("Shader preparation could not start.");
                        using(cancel.Register(()=>{try{if(!process.HasExited)process.Kill();}catch(InvalidOperationException){}catch(System.ComponentModel.Win32Exception){}})) {
                            var errors=process.StandardError.ReadToEndAsync();string line;
                            while((line=process.StandardOutput.ReadLine())!=null){log.WriteLine(line);log.Flush();progress(line.StartsWith("Prepared shader ")?line:"Preparing shaders…");}
                            process.WaitForExit();string error=errors.GetAwaiter().GetResult();log.Write(error);log.Flush();cancel.ThrowIfCancellationRequested();
                            if(process.ExitCode!=0)throw new IOException("Shader preparation failed. Retry installation; details are in GameData/logs/launcher-install.log. "+error);
                        }
                    }
                    cancel.ThrowIfCancellationRequested();
                    if(State(root)!=initial)throw new IOException("Game or installation files changed during setup. Retry installation.");
                    // Match the native PrepareGameCode receipt so Play skips its separate setup window.
                    AtomicText(nativeReceipt,ShaderIdentity(root)+"\n");
                    AtomicText(Receipt(root),initial);
                    progress("Installation complete. Select Play Game.");
                } finally{gate.ReleaseMutex();}
            }
        }
    }
}
