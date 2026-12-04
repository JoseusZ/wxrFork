using System;
using System.Windows.Forms;

namespace WxrInstaller
{
    static class Program
    {
        /// <summary>The setup window, so the extras can watch it.</summary>
        static Main MainForm;

        /// <summary>
        /// The main entry point for the application. Arguments: /modify, /uninstall, /root "&lt;folder&gt;" (see Main).
        ///
        /// THE TWO DOORS OF THIS PROGRAM
        /// This is ONE program with two doors:
        ///
        ///     WxrInstaller.exe              the setup wizard (what it always was)
        ///     WxrInstaller.exe /apps        the app manager (the launcher)
        ///
        /// The launcher is not a second .exe: it is this same program started with /apps.
        /// That is what the user asked for: one single executable that installs the system
        /// and that also manages the apps.
        ///
        /// /apps [folder]  the folder of the WXR environment (optional; the registry is
        ///                 asked first, then WXR_ROOT, then the default C:\WXR)
        /// </summary>
        [STAThread]
        static void Main(string[] args)
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);

            // the windows of this program speak the language of Windows
            Loc.Detect();

            // /lang es|en forces the language, for the people whose Windows is in a
            // language they do not want to read WXR in
            for (int i = 0; i < args.Length; i++)
            {
                if (!args[i].Equals("/lang", StringComparison.OrdinalIgnoreCase) &&
                    !args[i].Equals("-lang", StringComparison.OrdinalIgnoreCase)) continue;
                if (i + 1 >= args.Length) break;
                string l = args[i + 1].ToLowerInvariant();
                if (l.StartsWith("es")) Loc.Force(1);
                else if (l.StartsWith("en")) Loc.Force(0);
                break;
            }

            if (IsApps(args))
            {
                string root = null;
                for (int i = 0; i < args.Length; i++)
                    if (args[i].Equals("/apps", StringComparison.OrdinalIgnoreCase) ||
                        args[i].Equals("-apps", StringComparison.OrdinalIgnoreCase))
                    {
                        if (i + 1 < args.Length && !args[i + 1].StartsWith("/") && !args[i + 1].StartsWith("-"))
                            root = args[i + 1];
                        break;
                    }
                if (string.IsNullOrEmpty(root)) root = AppTool.WxrRoot();
                Application.Run(new AppsForm(root));
                return;
            }

            MainForm = new Main(args);
            MainLoc.Apply(MainForm);
            MainForm.Shown += delegate { InstallerExtras.Watch(MainForm); };
            Application.Run(MainForm);
        }

        static bool IsApps(string[] args)
        {
            foreach (string a in args)
                if (a.Equals("/apps", StringComparison.OrdinalIgnoreCase) || a.Equals("-apps", StringComparison.OrdinalIgnoreCase))
                    return true;
            return false;
        }
    }
}
