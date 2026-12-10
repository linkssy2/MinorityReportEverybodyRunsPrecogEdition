using System;
using System.Diagnostics;
using System.IO;
using System.Threading.Tasks;

namespace PrecogEdition {
    public static class LaunchDiagnostics {
        public static Task Monitor(Process process, string root) {
            return Task.Run(() => {
                try {
                    string folder=Path.Combine(root,"logs");Directory.CreateDirectory(folder);
                    string path=Path.Combine(folder,"support-"+DateTime.UtcNow.ToString("yyyyMMdd-HHmmss")+"-"+Guid.NewGuid().ToString("N")+".txt");
                    using(var log=new StreamWriter(new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.Read))) {
                        log.AutoFlush=true;
                        log.WriteLine("Precog support report; UTC "+DateTime.UtcNow.ToString("o"));
                        log.WriteLine("OS "+Environment.OSVersion+"; 64-bit "+Environment.Is64BitOperatingSystem);
                        foreach(string name in new[]{"MinorityReport.exe","MinorityReport.dll"})
                            log.WriteLine(name+" SHA256 "+ReleaseUpdate.Hash(Path.Combine(root,name)));
                        log.WriteLine("Process samples only; not frame times or VRAM. Runtime errors: logs/minority_report.log. No automatic upload.");
                        log.WriteLine("seconds,working_set_bytes,private_bytes,cpu_ms");
                        for(int sample=0;sample<3600;sample++) {
                            if(process.WaitForExit(1000)){log.WriteLine("Exit "+process.ExitCode);return;}
                            process.Refresh();
                            log.WriteLine((sample+1)+","+process.WorkingSet64+","+process.PrivateMemorySize64+","+process.TotalProcessorTime.TotalMilliseconds.ToString(System.Globalization.CultureInfo.InvariantCulture));
                        }
                        log.WriteLine("One-hour sample limit reached. Game continues.");
                    }
                } catch(Exception error) { Debug.WriteLine("Support report stopped: "+error.Message); }
                finally { process.Dispose(); }
            });
        }
    }
}
