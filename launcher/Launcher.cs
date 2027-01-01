using System;
using System.Diagnostics;
using System.IO;
using System.Reflection;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Markup;
using System.Windows.Media.Imaging;
using System.Windows.Media.Animation;
using System.Windows.Threading;

[assembly: AssemblyTitle("Minority Report Everybody Runs: Precog Edition")]
[assembly: AssemblyProduct("Minority Report Everybody Runs: Precog Edition")]
[assembly: AssemblyVersion("1.0.0.0")]

namespace PrecogEdition {
    public sealed class Launcher {
        readonly string root;
        readonly Window window;
        readonly DispatcherTimer timer;
        bool launching;
        CancellationTokenSource installation;
        string installationStatus;
        string failure;
        System.Threading.Tasks.Task diagnosticSession;
        public Window Window { get { return window; } }
        public static string GameDirectory(string directory) {
            string data = Path.Combine(Path.GetFullPath(directory),"GameData");
            return Directory.Exists(data) ? data : Path.GetFullPath(directory);
        }
        public static Process StartGame(string directory) {
            using (var gate = new Mutex(false,"Local\\MinorityReportPrecogLaunchGate")) {
                bool acquired;
                try { acquired = gate.WaitOne(0); } catch (AbandonedMutexException) { acquired = true; }
                if (!acquired) throw new IOException("The game is already starting.");
                try {
                    if (GameRunning()) throw new IOException("The game is already running. Select it on the taskbar.");
                    string missing = MissingBuild(directory); if (missing != null) throw new IOException(missing);
                    if(!GameInstallation.Ready(directory))throw new IOException("Open the launcher and select Install Game first.");
                    HdPack.Recover(directory);
                    string package=Directory.GetParent(directory).FullName;
                    if(File.Exists(Path.Combine(package,ReleaseUpdate.ManifestName)))ReleaseUpdate.Finish(package);
                    return Process.Start(GameStart(directory));
                } finally { gate.ReleaseMutex(); }
            }
        }
        T Get<T>(string name) where T : FrameworkElement { return (T)window.FindName(name); }

        public static ProcessStartInfo GameStart(string directory) {
            return new ProcessStartInfo(Path.Combine(Path.GetFullPath(directory), "MinorityReport.exe")) {
                WorkingDirectory = Path.GetFullPath(directory), UseShellExecute = true
            };
        }
        public static string MissingBuild(string directory) {
            foreach (string file in new[] { "MinorityReport.exe", "MinorityReport.dll" })
                if (!File.Exists(Path.Combine(directory, file))) return "Missing " + file + ". Keep this launcher beside the installed game.";
            return null;
        }
        public static bool GameRunning() {
            // Conservatively refuse a second instance even if its executable path cannot be read.
            var processes = Process.GetProcessesByName("MinorityReport");
            bool running = processes.Length != 0;
            foreach (var process in processes) process.Dispose();
            return running;
        }
        public Launcher(string directory) {
            root = Path.GetFullPath(directory);
            var assembly = Assembly.GetExecutingAssembly();
            using (var stream = assembly.GetManifestResourceStream("Precog.Window.xaml"))
                window = (Window)XamlReader.Load(stream);
            using (var stream = assembly.GetManifestResourceStream("Precog.Cover.png")) {
                var cover = new BitmapImage(); cover.BeginInit(); cover.CacheOption = BitmapCacheOption.OnLoad;
                cover.StreamSource = stream; cover.EndInit(); cover.Freeze(); Get<Image>("Cover").Source = cover;
            }
            using (var stream = assembly.GetManifestResourceStream("Precog.Icon.ico")) {
                var decoder = new IconBitmapDecoder(stream, BitmapCreateOptions.PreservePixelFormat, BitmapCacheOption.OnLoad);
                var icon = decoder.Frames[decoder.Frames.Count-1]; icon.Freeze(); window.Icon = icon;
            }
            Get<Button>("Play").Click += (s,e) => Play();
            Get<Button>("CancelSetup").Click += (s,e) => { if(installation!=null)installation.Cancel(); };
            Get<Button>("Options").Click += (s,e) => ShowHelp(true);
            Get<Button>("Updates").Click += (s,e) => CheckUpdates();
            Get<Button>("InstallTextures").Click += (s,e) => InstallTextures();
            Get<Button>("CancelInstall").Click += (s,e) => { if (installation != null) installation.Cancel(); };
            Get<Button>("Back").Click += (s,e) => ShowHelp(false);
            Get<Button>("Saves").Click += (s,e) => OpenFolder("hdd");
            Get<Button>("Files").Click += (s,e) => OpenFolder("");
            Get<Button>("Close").Click += (s,e) => window.Close();
            Get<Button>("Minimize").Click += (s,e) => window.WindowState = WindowState.Minimized;
            Get<Border>("DragBar").MouseLeftButtonDown += (s,e) => { if (e.ButtonState == MouseButtonState.Pressed) window.DragMove(); };
            var motion = (Storyboard)window.Resources["ScannerMotion"];
            window.Loaded += (s,e) => { if (SystemParameters.ClientAreaAnimation) motion.Begin(window, true); };
            window.StateChanged += (s,e) => { if (window.IsLoaded && SystemParameters.ClientAreaAnimation) { if (window.WindowState == WindowState.Minimized) motion.Pause(window); else motion.Resume(window); } };
            window.PreviewKeyDown += (s,e) => { if (e.Key == Key.Escape && Get<StackPanel>("Help").Visibility == Visibility.Visible) { ShowHelp(false); e.Handled = true; } };
            window.Activated += (s,e) => Refresh();
            window.Closing += (s,e) => { if (installation != null) { installation.Cancel(); e.Cancel = true; installationStatus = "Canceling installation safely…"; Refresh(); } };
            window.Closing += (s,e) => { if(diagnosticSession!=null && !diagnosticSession.IsCompleted) { e.Cancel=true; failure="Diagnostic recording active. Close the game before closing this launcher.";Refresh(); } };
            timer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1) };
            timer.Tick += (s,e) => Refresh(); timer.Start();
            window.Closed += (s,e) => { timer.Stop(); motion.Remove(window); };
            Refresh();
        }
        void ShowHelp(bool show) {
            Get<StackPanel>("Home").Visibility = show ? Visibility.Collapsed : Visibility.Visible;
            Get<ScrollViewer>("HomeScroll").Visibility = show ? Visibility.Collapsed : Visibility.Visible;
            Get<StackPanel>("Help").Visibility = show ? Visibility.Visible : Visibility.Collapsed;
            Get<ScrollViewer>("HelpScroll").Visibility = show ? Visibility.Visible : Visibility.Collapsed;
            Get<Button>(show ? "Back" : "Options").Focus();
        }
        void Refresh() {
            try {
                bool running = GameRunning(); string missing = MissingBuild(root);
                Get<Button>("Play").IsEnabled = !running && !launching && installation == null && missing == null;
                Get<Button>("InstallTextures").IsEnabled = !running && !launching && installation == null;
                Get<CheckBox>("Diagnostics").IsEnabled = !running && !launching && installation == null;
                Get<Button>("Updates").IsEnabled = !ReleaseUpdate.Managed && !running && !launching && installation == null && File.Exists(Path.Combine(Directory.GetParent(root).FullName,ReleaseUpdate.ManifestName));
                bool ready=GameInstallation.Ready(root);
                Get<Button>("Play").Content = running ? "GAME RUNNING" : launching ? "STARTING…" : installation!=null ? "INSTALLING…" : ready ? "PLAY GAME" : "INSTALL GAME";
                Get<TextBlock>("Status").Text = installationStatus ?? failure ?? (running ? "Game running. Close it before installing HD textures." : missing ?? (ready ? "Ready to play. Your saves and settings are preserved." : "Install your game first. Put your Xbox ISO in assets, then select Install Game."));
            } catch (Exception error) {
                Get<Button>("Play").IsEnabled = false;
                Get<TextBlock>("Status").Text = "Unable to check the game: " + error.Message;
            }
        }
        async void Play() {
            if (launching || installation != null) return;
            if(!GameInstallation.Ready(root)){await InstallGame();return;}
            failure = null;
            try {
                if (GameRunning()) { Refresh(); return; }
                string missing = MissingBuild(root);
                if (missing != null) throw new IOException(missing);
                launching = true; Refresh();
                bool diagnostics=Get<CheckBox>("Diagnostics").IsChecked==true;
                installationStatus="Starting game installation or gameplay…";Refresh();
                using (var process = await System.Threading.Tasks.Task.Run(()=>StartGame(root))) {
                    if (process == null) throw new IOException("Windows did not start the game.");
                    if(diagnostics) diagnosticSession=LaunchDiagnostics.Monitor(Process.GetProcessById(process.Id),root);
                    await System.Threading.Tasks.Task.Delay(1800);
                    if (process.HasExited && !GameRunning())
                        throw new IOException("The game closed during startup (exit " + process.ExitCode + "). Check the logs folder inside Game Folder.");
                }
                window.WindowState = WindowState.Minimized;
            } catch (Exception error) { failure = "Could not launch: " + error.Message; }
            finally { launching = false; installationStatus=null; Refresh(); }
        }
        async System.Threading.Tasks.Task InstallGame() {
            string selectedIso=null;
            try {
            if(GameInstallation.NeedsSource(root)) {
                var picker=new Microsoft.Win32.OpenFileDialog {Title="Select your Minority Report Xbox ISO",Filter="Xbox ISO (*.iso)|*.iso",CheckFileExists=true,Multiselect=false};
                if(picker.ShowDialog(window)!=true)return;
                selectedIso=picker.FileName;
            }
            }catch(Exception error){failure="Could not select game: "+error.Message;Refresh();return;}
            installation=new CancellationTokenSource();failure=null;
            Get<ProgressBar>("SetupProgress").Visibility=Visibility.Visible;
            Get<Button>("CancelSetup").Visibility=Visibility.Visible;
            installationStatus="Starting installation…";Refresh();
            try {
                var progress=new Progress<string>(message=>{installationStatus=message;Refresh();});
                var token=installation.Token;
                await System.Threading.Tasks.Task.Run(()=>GameInstallation.Install(root,message=>((IProgress<string>)progress).Report(message),token,selectedIso));
                failure="Installation complete. Select Play Game.";
            }catch(OperationCanceledException){failure="Installation canceled. Select Install Game to retry.";}
            catch(Exception error){failure="Installation failed: "+error.Message;}
            finally {
                installation.Dispose();installation=null;installationStatus=null;
                Get<ProgressBar>("SetupProgress").Visibility=Visibility.Collapsed;
                Get<Button>("CancelSetup").Visibility=Visibility.Collapsed;Refresh();
            }
        }
        async void CheckUpdates() {
            if(installation!=null || launching)return;
            launching=true;failure=null;installationStatus="Checking verified releases…";Refresh();
            try {
                string package=Directory.GetParent(root).FullName;
                var offer=await System.Threading.Tasks.Task.Run(()=>ReleaseUpdate.Check(package));
                if(offer==null){failure="No compatible verified update is published."+ReleaseUpdate.Partial;return;}
                if(offer.archive==null) {
                    if(MessageBox.Show(window,"Version "+offer.version+" is available as a full Windows ZIP. Open its release page?"+ReleaseUpdate.Partial,"Precog Edition update",MessageBoxButton.YesNo,MessageBoxImage.Question)==MessageBoxResult.Yes)
                        Process.Start(new ProcessStartInfo(offer.release_url){UseShellExecute=true});
                    return;
                }
                if(MessageBox.Show(window,"Install verified release "+offer.version+"? Only changed program files will download. Your assets, saves, settings and HD textures stay in place."+ReleaseUpdate.Partial,"Precog Edition update",MessageBoxButton.YesNo,MessageBoxImage.Question)!=MessageBoxResult.Yes)return;
                installation=new CancellationTokenSource();
                var progress=new Progress<string>(message=>{installationStatus=message;Refresh();});
                await System.Threading.Tasks.Task.Run(()=>ReleaseUpdate.DownloadAndStage(package,offer,message=>((IProgress<string>)progress).Report(message),installation.Token));
                if(GameRunning())throw new IOException("Close the game before applying the staged update.");
                string worker=Path.Combine(root,"cache","update-worker-"+Guid.NewGuid().ToString("N")+".exe");
                Directory.CreateDirectory(Path.GetDirectoryName(worker));File.Copy(Path.Combine(root,"Precog Update.exe"),worker);
                Process.Start(new ProcessStartInfo(worker,ReleaseUpdate.Quote(package)+" "+Process.GetCurrentProcess().Id){WorkingDirectory=package,UseShellExecute=true});
                installation.Dispose();installation=null;launching=false;window.Close();
            }catch(OperationCanceledException){failure="Update canceled. Installed files are unchanged.";}
            catch(Exception error){failure="Update unavailable: "+error.Message;}
            finally{if(installation!=null){installation.Dispose();installation=null;}launching=false;installationStatus=null;Refresh();}
        }
        async void InstallTextures() {
            if (installation != null || launching) return;
            try {
                if (GameRunning()) throw new IOException("Close the game before installing HD textures.");
                var picker = new Microsoft.Win32.OpenFileDialog { Title = "Install Precog Edition HD textures", Filter = "Precog HD texture ZIP (*.zip)|*.zip", CheckFileExists = true, Multiselect = false };
                if (picker.ShowDialog(window) != true) return;
                installation = new CancellationTokenSource(); failure = null;
                installationStatus = "Preparing HD texture installation…";
                Get<ProgressBar>("InstallProgress").Visibility = Visibility.Visible;
                Get<Button>("CancelInstall").Visibility = Visibility.Visible;
                Refresh();
                var progress = new Progress<string>(message => { if (installation != null) { installationStatus = message; Refresh(); } });
                var token = installation.Token;
                string backup = await System.Threading.Tasks.Task.Run(() => HdPack.Install(root, picker.FileName, message => ((IProgress<string>)progress).Report(message), token, () => {
                    if (GameRunning()) throw new IOException("The game started during installation. Close it and try again.");
                }));
                failure = "HD textures installed. Restart the game to use them." + (backup == null ? "" : " Previous pack saved in textures/" + Path.GetFileName(backup) + ".");
            } catch (OperationCanceledException) { failure = "Installation canceled. Your previous textures are unchanged."; }
            catch (Exception error) { failure = "Could not install HD textures: " + error.Message; }
            finally {
                if (installation != null) { installation.Dispose(); installation = null; }
                installationStatus = null;
                Get<ProgressBar>("InstallProgress").Visibility = Visibility.Collapsed;
                Get<Button>("CancelInstall").Visibility = Visibility.Collapsed;
                Refresh();
            }
        }
        void OpenFolder(string relative) {
            try {
                string directory = Path.Combine(root, relative);
                if (!Directory.Exists(directory)) throw new IOException("This folder is not available yet. Run the game once to create it.");
                Process.Start(new ProcessStartInfo(directory) { UseShellExecute = true });
                failure = null;
            } catch (Exception error) { failure = error.Message; }
            Refresh();
        }
        [STAThread] public static int Main() {
            bool first;
            // A single launcher also serializes Play clicks across launcher windows.
            using (var mutex = new Mutex(true, "Local\\MinorityReportPrecogLauncher", out first)) {
                if (!first) { MessageBox.Show("The Precog Edition launcher is already open. Select it on the taskbar.", "Precog Edition"); return 0; }
                try {
                    string root = GameDirectory(AppDomain.CurrentDomain.BaseDirectory);
                    string package=Directory.GetParent(root).FullName;
                    if(File.Exists(Path.Combine(package,ReleaseUpdate.ManifestName))) {
                        using(var gate=new Mutex(false,"Local\\MinorityReportPrecogLaunchGate")) {
                            bool acquired;try{acquired=gate.WaitOne(0);}catch(AbandonedMutexException){acquired=true;}
                            if(!acquired)throw new IOException("An update or installation is active.");
                            try{if(!GameRunning())ReleaseUpdate.Finish(package);}
                            finally{gate.ReleaseMutex();}
                        }
                    }
                    if (File.Exists(Path.Combine(root,"textures","precog-install.pending"))) {
                        if (GameRunning()) throw new IOException("Close the game before recovering an interrupted texture installation.");
                        HdPack.Recover(root);
                    }
                    var app = new Application(); var launcher = new Launcher(root); app.Run(launcher.Window); return 0;
                }
                catch (Exception error) { MessageBox.Show(error.Message, "Precog Edition launcher", MessageBoxButton.OK, MessageBoxImage.Error); return 1; }
                finally { mutex.ReleaseMutex(); }
            }
        }
    }
}
