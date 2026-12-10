using System;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Media.Animation;
using PrecogEdition;

static class LauncherTests {
    static void Check(bool value, string message) { if (!value) throw new Exception(message); }
    static void Tick() {
        var frame = new System.Windows.Threading.DispatcherFrame();
        var timer = new System.Windows.Threading.DispatcherTimer { Interval = TimeSpan.FromMilliseconds(60) };
        timer.Tick += (s,e) => { timer.Stop(); frame.Continue = false; };
        timer.Start(); System.Windows.Threading.Dispatcher.PushFrame(frame);
    }
    [STAThread] public static int Main(string[] args) {
        if(args.Length==3 && args[0]=="--verify-import") {
            try {
                string root=Path.GetFullPath(args[1]),source=Path.GetFullPath(args[2]);
                Check(GameInstallation.NeedsSource(root),"Empty assets needs picker");
                var cancel=new System.Threading.CancellationTokenSource();
                try{GameInstallation.ImportIso(root,source,message=>{if(message.StartsWith("Copying ISO"))cancel.Cancel();},cancel.Token);throw new Exception("Canceled import succeeded");}catch(OperationCanceledException){}
                string assets=Path.Combine(Directory.GetParent(root).FullName,"assets");
                Check(GameInstallation.NeedsSource(root) && Directory.GetFiles(assets).Length==0,"Canceled copy leaves no partial ISO");
                GameInstallation.ImportIso(root,source,Console.WriteLine,System.Threading.CancellationToken.None);
                Check(!GameInstallation.NeedsSource(root),"Imported ISO suppresses picker");
                string destination=Path.Combine(assets,Path.GetFileName(source));
                Check(ReleaseUpdate.Hash(source)==ReleaseUpdate.Hash(destination),"Imported ISO unchanged byte-for-byte");
                try{GameInstallation.ImportIso(root,source,Console.WriteLine,System.Threading.CancellationToken.None);throw new Exception("Existing ISO overwritten");}catch(IOException){}
                Console.WriteLine("PASS ISO import, cancellation cleanup, byte-identical copy and overwrite refusal");return 0;
            }catch(Exception error){Console.Error.WriteLine(error);return 1;}
        }
        if(args.Length==2 && args[0]=="--verify-install") {
            try {
                string root=Path.GetFullPath(args[1]);Check(!GameInstallation.Ready(root),"Fresh install is not ready");
                var fresh=new Launcher(root);Check(((Button)fresh.Window.FindName("Play")).Content.ToString()=="INSTALL GAME","Fresh real build says Install Game");fresh.Window.Close();
                GameInstallation.Install(root,Console.WriteLine,System.Threading.CancellationToken.None);
                Check(GameInstallation.Ready(root),"Successful setup enables Play");
                Check(GameInstallation.Ready(root.ToLowerInvariant()),"Windows path casing does not invalidate installation");
                using(var native=System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(Path.Combine(root,"Precog Shader Prep.exe"),"--check-install"){WorkingDirectory=root,UseShellExecute=false,CreateNoWindow=true})) {
                    native.WaitForExit();Check(native.ExitCode==0,"Native compiler identity agrees with launcher installation receipt");
                }
                string compiler=Path.Combine(root,"d3dcompiler_47.dll");DateTime compilerTime=File.GetLastWriteTimeUtc(compiler);
                File.SetLastWriteTimeUtc(compiler,compilerTime.AddSeconds(4));Check(!GameInstallation.Ready(root),"Changed bundled compiler invalidates readiness");File.SetLastWriteTimeUtc(compiler,compilerTime);
                Check(GameInstallation.Ready(root),"Restoring bundled compiler restores readiness");
                var ready=new Launcher(root);Check(((Button)ready.Window.FindName("Play")).Content.ToString()=="PLAY GAME","Completed real build says Play Game");ready.Window.Close();
                string receipt=Path.Combine(root,"cache","launcher-install-v1.txt");
                File.WriteAllText(receipt,"invalid");Check(!GameInstallation.Ready(root),"Invalid receipt cannot enable Play");
                var cancel=new System.Threading.CancellationTokenSource();cancel.Cancel();
                try{GameInstallation.Install(root,Console.WriteLine,cancel.Token);throw new Exception("Canceled install succeeded");}catch(OperationCanceledException){}
                Check(!GameInstallation.Ready(root),"Cancellation stays unready");
                GameInstallation.Install(root,Console.WriteLine,System.Threading.CancellationToken.None);
                Check(GameInstallation.Ready(root),"Retry succeeds");
                string helper=Path.Combine(root,"Precog Shader Prep.exe");DateTime saved=File.GetLastWriteTimeUtc(helper);
                File.SetLastWriteTimeUtc(helper,saved.AddSeconds(4));Check(!GameInstallation.Ready(root),"Changed helper requires setup");File.SetLastWriteTimeUtc(helper,saved);
                string shader=Directory.GetFiles(Path.Combine(root,"shader-sources"),"*.hlsl")[0];byte[] original=File.ReadAllBytes(shader);
                File.AppendAllText(shader,"invalid");
                try{GameInstallation.Install(root,Console.WriteLine,System.Threading.CancellationToken.None);throw new Exception("Corrupt source accepted");}catch(IOException){}
                Check(!GameInstallation.Ready(root),"Failed shader preparation cannot enable Play");File.WriteAllBytes(shader,original);
                GameInstallation.Install(root,Console.WriteLine,System.Threading.CancellationToken.None);
                Check(GameInstallation.Ready(root),"Recovery after failure succeeds");
                Console.WriteLine("PASS real installation, receipt gating, cancellation and warm retry; no game launched.");return 0;
            }catch(Exception error){Console.Error.WriteLine(error);return 1;}
        }
        if(args.Length==2 && args[0]=="--verify-disc") {
            try{GameInstallation.ValidateSource(args[1]);Console.WriteLine("PASS supported disc XBE verified");return 0;}
            catch(Exception error){Console.Error.WriteLine(error);return 1;}
        }
        if (args.Length == 2 && args[0] == "--verify-pack") {
            string stage=Path.Combine(Path.GetDirectoryName(Path.GetFullPath(args[1])),".precog-validation-"+Guid.NewGuid().ToString("N"));
            try { HdPack.Extract(args[1],stage,Console.WriteLine,System.Threading.CancellationToken.None);Console.WriteLine("PASS real archive: all selected textures extracted and SHA-256 verified; no installed files changed.");return 0; }
            catch(Exception error) { Console.Error.WriteLine(error);return 1; }
            finally { if(Directory.Exists(stage))Directory.Delete(stage,true); }
        }
        string fixture = Path.Combine(Path.GetTempPath(), "Precog launcher " + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(fixture);
        try {
            HdPackTests.Run(fixture);
            ReleaseUpdateTests.Run(fixture);
            Check(Launcher.MissingBuild(fixture).Contains("MinorityReport.exe"), "Missing EXE gate");
            File.WriteAllText(Path.Combine(fixture, "MinorityReport.exe"), "fixture");
            Check(Launcher.MissingBuild(fixture).Contains("MinorityReport.dll"), "Missing DLL gate");
            File.WriteAllText(Path.Combine(fixture, "MinorityReport.dll"), "fixture");
            using(var sample=System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(Environment.GetEnvironmentVariable("ComSpec"),"/d /c exit 7"){UseShellExecute=false,CreateNoWindow=true})) {
                LaunchDiagnostics.Monitor(sample,fixture).GetAwaiter().GetResult();
                string report=File.ReadAllText(Directory.GetFiles(Path.Combine(fixture,"logs"),"support-*.txt")[0]);
                Check(report.Contains("SHA256") && report.Contains("Exit 7"),"Opt-in report records exact build and process exit");
            }
            Check(Launcher.MissingBuild(fixture) == null, "Installed pair gate");
            var start = Launcher.GameStart(fixture);
            Check(start.FileName == Path.Combine(fixture, "MinorityReport.exe"), "Exact executable with spaces");
            Check(start.WorkingDirectory == fixture && start.UseShellExecute && start.Arguments == "", "Launch directory and shell contract");
            Directory.CreateDirectory(Path.Combine(fixture,"GameData"));
            Check(Launcher.GameDirectory(fixture)==Path.Combine(fixture,"GameData"),"Portable relative GameData path");
            File.Delete(Path.Combine(fixture, "MinorityReport.exe"));
            var launcher = new Launcher(fixture); var window = launcher.Window;
            Check(((CheckBox)window.FindName("Diagnostics")).IsChecked!=true,"Diagnostics opt-in defaults off");
            string previousManaged=Environment.GetEnvironmentVariable("RECOMPLAUNCHER");
            try { Environment.SetEnvironmentVariable("RECOMPLAUNCHER","1");Check(ReleaseUpdate.Check(fixture)==null,"Managed updates do not query standalone releases"); }
            finally { Environment.SetEnvironmentVariable("RECOMPLAUNCHER",previousManaged); }
            Check(!((Button)window.FindName("Play")).IsEnabled, "Missing build disables Play");
            Check(((Button)window.FindName("Play")).Content.ToString()=="INSTALL GAME" || Launcher.GameRunning(),"Fresh installation label");
            Check(window.FindName("SetupProgress")!=null && window.FindName("CancelSetup")!=null,"Installation progress and cancellation inside launcher");
            Check(((TextBlock)window.FindName("Status")).Text.Contains("Missing") || Launcher.GameRunning(), "Actionable readiness status");
            Check(window.Title == "Minority Report Everybody Runs: Precog Edition", "Exact user title");
            Check(window.Icon != null, "Shared taskbar icon");
            Check(window.Icon.Width==256 && window.Icon.Height==256,"Full-size icon source instead of the default 16-pixel frame");
            Check(window.FindName("Prepare")==null,"No standalone shader preparation button");
            Check(((Image)window.FindName("Cover")).Source.Width > 1000, "Embedded cover decodes");
            var options = (Button)window.FindName("Options");
            options.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Check(((StackPanel)window.FindName("Help")).Visibility == Visibility.Visible, "Options route");
            Check(((StackPanel)window.FindName("Home")).Visibility == Visibility.Collapsed, "Exclusive pages");
            ((Button)window.FindName("Back")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Check(((StackPanel)window.FindName("Home")).Visibility == Visibility.Visible, "Back route");
            var content = (FrameworkElement)window.Content;
            foreach (var size in new[] {new Size(1100,760), new Size(960,700)}) {
                foreach (bool help in new[] {false,true}) {
                    ((Button)window.FindName(help ? "Options" : "Back")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
                    content.Measure(size); content.Arrange(new Rect(size)); content.UpdateLayout();
                    var active = (FrameworkElement)window.FindName(help ? "HelpScroll" : "HomeScroll");
                    var status = (TextBlock)window.FindName("Status");
                    var bottom = active.TranslatePoint(new Point(0, active.ActualHeight), content);
                    var statusTop = status.TranslatePoint(new Point(0,0), content);
                    Check(bottom.Y <= statusTop.Y, "Page does not overlap status at " + size);
                    Check(active.ActualWidth > 330, "Readable page width");
                }
            }
            var motion = (Storyboard)window.Resources["ScannerMotion"];
            motion.Begin(window, true);
            motion.SeekAlignedToLastTick(window, TimeSpan.FromSeconds(2), TimeSeekOrigin.BeginTime);
            Check(((RotateTransform)window.FindName("RingRotation")).Angle > 0, "Ring animation advances");
            Check(((TranslateTransform)window.FindName("Sweep")).Y > -240, "Scanner animation advances");
            motion.Pause(window);
            Tick();
            Check(motion.GetIsPaused(window), "Animation pauses");
            motion.Resume(window);
            Tick();
            Check(!motion.GetIsPaused(window), "Animation resumes");
            motion.Remove(window);
            window.Close();
            Console.WriteLine("PASS: missing build gates; launch path with spaces; embedded cover/title; Options/Back; two window sizes; scanner/ring advance and pause/resume; unchanged user files.");
            return 0;
        } catch (Exception error) { Console.Error.WriteLine(error); return 1; }
        finally { Directory.Delete(fixture, true); }
    }
}
