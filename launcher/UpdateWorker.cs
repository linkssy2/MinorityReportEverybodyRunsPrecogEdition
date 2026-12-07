using System;
using System.Diagnostics;
using System.IO;
using System.Threading;
using System.Windows;

namespace PrecogEdition {
    public static class UpdateWorker {
        [STAThread] public static int Main(string[] args) {
            try {
                if(args.Length!=2)throw new IOException("Update must be started from the launcher.");
                string root=Path.GetFullPath(args[0]);int pid=int.Parse(args[1]);
                try {using(var parent=Process.GetProcessById(pid))if(!parent.WaitForExit(60000))throw new IOException("Close the launcher before updating.");}catch(ArgumentException){}
                using(var gate=new Mutex(false,"Local\\MinorityReportPrecogLaunchGate")) {
                    bool acquired;try{acquired=gate.WaitOne(0);}catch(AbandonedMutexException){acquired=true;}
                    if(!acquired)throw new IOException("The game or an installation is active.");
                    try {ReleaseUpdate.Apply(root,()=>{if(Launcher.GameRunning())throw new IOException("Close the game before updating.");});}
                    finally {gate.ReleaseMutex();}
                }
                // This helper runs from a separate temporary copy; the next launcher archives staging.
                Process.Start(new ProcessStartInfo(Path.Combine(root,"Precog Edition Launcher.exe")){WorkingDirectory=root,UseShellExecute=true});
                return 0;
            }catch(Exception error){MessageBox.Show("Update not completed: "+error.Message+"\nRestart the launcher to recover. Your assets and saves are preserved.","Precog Edition update",MessageBoxButton.OK,MessageBoxImage.Error);return 1;}
        }
    }
}
