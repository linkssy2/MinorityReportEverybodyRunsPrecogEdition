using System;
using System.Windows;
namespace PrecogEdition {
    public static class DirectPlay {
        [STAThread] public static int Main() {
            try {
                if(!GameInstallation.Ready(Launcher.GameDirectory(AppDomain.CurrentDomain.BaseDirectory)))return Launcher.Main();
                using (var process = Launcher.StartGame(Launcher.GameDirectory(AppDomain.CurrentDomain.BaseDirectory))) {
                    if (process == null) throw new InvalidOperationException("Windows did not start the game.");
                }
                return 0;
            } catch (Exception error) {
                MessageBox.Show(error.Message,"Minority Report Everybody Runs: Precog Edition",MessageBoxButton.OK,MessageBoxImage.Error);
                return 1;
            }
        }
    }
}
