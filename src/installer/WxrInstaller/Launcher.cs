using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Windows.Forms;

namespace WxrInstaller
{
    /// <summary>
    /// The launcher: the window the user opens to manage the apps.
    ///
    /// WHAT IT IS
    /// A very small program: it finds the WXR environment, opens the app manager (AppsForm)
    /// and, if the environment is not there, says so in a sentence.
    ///
    /// WHY IT IS PART OF THE INSTALLER'S EXECUTABLE
    /// The user asked for the whole thing to be ONE program.  So the launcher is not a second
    /// .exe: it is this same WxrInstaller.exe started with the /apps argument.  The setup
    /// program (the wizard) and the launcher are two doors into the same program.
    ///
    /// THE SHORTCUTS
    /// The Start menu entry and the taskbar entry are .lnk files that point at this same
    /// program with the /apps argument.  The .lnk is made here, with the same shell APIs
    /// the launcher uses (IShellLinkW), so Windows shows the same icon and the same
    /// description it would show for any other program.
    /// </summary>
    public static class Launcher
    {
        /// <summary>The AUMID-free way to start the app manager: this program with /apps.</summary>
        public const string AppsArgument = "/apps";

        /// <summary>
        /// The name of the Start menu folder and of the shortcuts: "WXR Apps".
        /// </summary>
        public static string ShortcutName { get { return Loc.S(2); } }

        /// <summary>
        /// Opens the app manager.  Returns the process exit code: 0 when the window was
        /// shown, something else when it could not be shown.
        /// </summary>
        public static int Run()
        {
            Loc.Detect();
            string root = AppTool.WxrRoot();
            if (!IsInstalled(root))
            {
                MessageBox.Show(Loc.S(72) + "\n" + Loc.S(94), Loc.S(2), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return 1;
            }
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new AppsForm(root));
            return 0;
        }

        /// <summary>A WXR environment: the environment.ini with the WXR marker.</summary>
        public static bool IsInstalled(string root)
        {
            try
            {
                if (string.IsNullOrEmpty(root)) return false;
                string ini = Path.Combine(root, "environment.ini");
                if (!File.Exists(ini)) return false;
                foreach (string line in File.ReadAllLines(ini))
                    if (line.Trim().StartsWith("product=WXR", StringComparison.OrdinalIgnoreCase)) return true;
            }
            catch (Exception) { }
            return false;
        }

        /// <summary>
        /// Creates the shortcut of the app manager.
        /// </summary>
        /// <param name="folder">where the .lnk goes (the Start menu folder, the taskbar folder)</param>
        /// <param name="name">the name of the .lnk</param>
        /// <param name="exe">the program the shortcut points at</param>
        /// <param name="args">the arguments of the shortcut</param>
        /// <param name="icon">the icon to show (null: the icon of the program itself)</param>
        /// <param name="problems">where the reason of a failure is written (may be null)</param>
        /// <returns>the path of the .lnk, or null when it could not be made</returns>
        public static string MakeShortcut(string folder, string name, string exe, string args, string icon)
        {
            return MakeShortcut(folder, name, exe, args, icon, null);
        }

        /// <summary>
        /// Creates the shortcut of the app manager.
        /// </summary>
        /// <param name="folder">where the .lnk goes (the Start menu folder, the taskbar folder)</param>
        /// <param name="name">the name of the .lnk</param>
        /// <param name="exe">the program the shortcut points at</param>
        /// <param name="args">the arguments of the shortcut</param>
        /// <param name="icon">the icon to show (null: the icon of the program itself)</param>
        /// <param name="problems">where the reason of a failure is written (may be null)</param>
        /// <returns>the path of the .lnk, or null when it could not be made</returns>
        public static string MakeShortcut(string folder, string name, string exe, string args, string icon, List<string> problems)
        {
            try
            {
                Directory.CreateDirectory(folder);
                string lnk = Path.Combine(folder, name + ".lnk");
                Type shell = Type.GetTypeFromProgID("WScript.Shell");
                if (shell == null) { if (problems != null) problems.Add(Loc.S(157)); return null; }
                object sh = Activator.CreateInstance(shell);
                object link = shell.InvokeMember("CreateShortcut", System.Reflection.BindingFlags.InvokeMethod, null, sh, new object[] { lnk });
                shell.InvokeMember("TargetPath", System.Reflection.BindingFlags.SetProperty, null, link, new object[] { exe });
                shell.InvokeMember("Arguments", System.Reflection.BindingFlags.SetProperty, null, link, new object[] { args });
                shell.InvokeMember("WorkingDirectory", System.Reflection.BindingFlags.SetProperty, null, link, new object[] { Path.GetDirectoryName(exe) });
                shell.InvokeMember("Description", System.Reflection.BindingFlags.SetProperty, null, link, new object[] { ShortcutName });
                if (!string.IsNullOrEmpty(icon) && File.Exists(icon))
                    shell.InvokeMember("IconLocation", System.Reflection.BindingFlags.SetProperty, null, link, new object[] { icon + ",0" });
                else
                    shell.InvokeMember("IconLocation", System.Reflection.BindingFlags.SetProperty, null, link, new object[] { exe + ",0" });
                shell.InvokeMember("Save", System.Reflection.BindingFlags.InvokeMethod, null, link, null);
                if (!File.Exists(lnk)) { if (problems != null) problems.Add(Loc.S(157)); return null; }
                return lnk;
            }
            catch (Exception ex)
            {
                if (problems != null) problems.Add(ex.Message);
                return null;
            }
        }

        /// <summary>
        /// The folders of the shortcuts: the Start menu (Programs\WXR) and the taskbar (the
        /// Quick Launch bar of Windows 7, which is what the taskbar shows).
        /// </summary>
        public static string StartMenuFolder()
        {
            string programs = Environment.GetFolderPath(Environment.SpecialFolder.Programs);
            if (string.IsNullOrEmpty(programs)) return null;
            return Path.Combine(programs, "WXR");
        }

        public static string TaskbarFolder()
        {
            string appdata = Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData);
            if (string.IsNullOrEmpty(appdata)) return null;
            return Path.Combine(appdata, @"Microsoft\Internet Explorer\Quick Launch");
        }

        /// <summary>
        /// Creates the two shortcuts the installer asks about.  It returns the paths that
        /// were really made, so the installer can tell the user which ones are there.
        /// A shortcut that could not be made is reported in problems, not ignored.
        /// </summary>
        public static string[] CreateShortcuts(bool startMenu, bool taskbar, string exe)
        {
            List<string> problems = new List<string>();
            string[] made = CreateShortcuts(startMenu, taskbar, exe, problems);
            return made;
        }

        /// <summary>
        /// Creates the two shortcuts the installer asks about.  It returns the paths that
        /// were really made, so the installer can tell the user which ones are there.
        /// A shortcut that could not be made is reported in problems, not ignored.
        /// </summary>
        public static string[] CreateShortcuts(bool startMenu, bool taskbar, string exe, List<string> problems)
        {
            List<string> made = new List<string>();
            if (startMenu)
            {
                string f = StartMenuFolder();
                if (f != null)
                {
                    string p = MakeShortcut(f, ShortcutName, exe, AppsArgument, null, problems);
                    if (p != null) made.Add(p);
                }
                else if (problems != null) problems.Add(Loc.S(142) + ": " + Loc.S(157));
            }
            if (taskbar)
            {
                string f = TaskbarFolder();
                if (f != null)
                {
                    string p = MakeShortcut(f, ShortcutName, exe, AppsArgument, null, problems);
                    if (p != null) made.Add(p);
                }
                else if (problems != null) problems.Add(Loc.S(144) + ": " + Loc.S(157));
            }
            return made.ToArray();
        }
    }
}
