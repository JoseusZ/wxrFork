using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Windows.Forms;

namespace WxrInstaller
{
    /// <summary>
    /// The bridge from the app manager to the WXR command line tools.
    ///
    /// WHY THIS CLASS EXISTS
    /// The app manager shows a list of apps, downloads apps from the Store, installs a .msix,
    /// creates the Start menu entries, starts an app and uninstalls one.  Every one of those
    /// things is already done by a command line tool that knows how to do it properly:
    ///
    ///     wxrpkg list --json          the installed packages
    ///     wxrpkg store --lines        download and install a free Store app
    ///     wxrpkg add --lines          install a .msix / .appxbundle
    ///     wxrpkg remove --lines       uninstall a package
    ///     wxrpkg gdk --lines          the runtime of GDK games
    ///     wxr sync --lines            the Start menu entries, the icons and the names
    ///     wxr activate --lines        start an app
    ///
    /// This class only starts those tools and reads what they answer.  It holds no knowledge
    /// of how an app is installed: the tools do that, so a change in the tools reaches the
    /// window for free and the two can never disagree.
    ///
    /// It is the same shape as SetupTool (which drives wxrsetup.exe) and it uses the same
    /// parser (LineTool), because all the tools answer in the same format.
    /// </summary>
    public static class AppTool
    {
        /// <summary>Where the tools live: the folder this program was started from.</summary>
        public static string ToolDir { get { return Application.StartupPath; } }

        /// <summary>wxrpkg.exe, next to this program (in &lt;root&gt;\Layer when installed).</summary>
        public static string PkgExe { get { return Find("wxrpkg.exe"); } }
        /// <summary>wxr.exe, next to this program.</summary>
        public static string LauncherExe { get { return Find("wxr.exe"); } }

        /// <summary>
        /// The tools are next to this program in the release bundle, and in &lt;root&gt;\Layer once
        /// WXR is installed.  The bundle is tried first, then the installed copy.
        /// </summary>
        static string Find(string name)
        {
            string p = Path.Combine(ToolDir, name);
            if (File.Exists(p)) return p;
            // the release bundle puts the tools in the layer\ folder next to the setup program
            p = Path.Combine(Path.Combine(ToolDir, "layer"), name);
            if (File.Exists(p)) return p;
            string root = WxrRoot();
            if (root != null)
            {
                p = Path.Combine(Path.Combine(root, "Layer"), name);
                if (File.Exists(p)) return p;
            }
            return Path.Combine(ToolDir, name);   // not found: the caller reports it
        }

        /// <summary>
        /// The WXR environment folder: from the registry, from the bundle, or the default.
        ///
        /// The registry is the one that always works: wxrsetup writes HKLM\SOFTWARE\Wxr\Root
        /// when it installs the setup program, so the launcher finds the environment from
        /// any folder (the Start menu shortcut, for instance).
        /// </summary>
        public static string WxrRoot()
        {
            try
            {
                using (Microsoft.Win32.RegistryKey k = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Wxr"))
                    if (k != null)
                    {
                        string v = k.GetValue("Root") as string;
                        if (!string.IsNullOrEmpty(v)) return v.TrimEnd('\\');
                    }
            }
            catch (Exception) { }   // no rights, no key: the other ways are tried
            string env = Environment.GetEnvironmentVariable("WXR_ROOT");
            if (!string.IsNullOrEmpty(env)) return env.TrimEnd('\\');
            // this program runs from <root>\Setup in an installed copy: that is the root
            string me = Path.GetFullPath(ToolDir).TrimEnd('\\');
            if (string.Equals(Path.GetFileName(me), "Setup", StringComparison.OrdinalIgnoreCase))
            {
                string parent = Path.GetDirectoryName(me);
                if (!string.IsNullOrEmpty(parent) && File.Exists(Path.Combine(parent, "environment.ini"))) return parent;
            }
            return "C:\\WXR";
        }

        static Process current;      // the tool that is running right now, so Cancel can stop it

        /// <summary>
        /// Runs one of the tools with --lines and collects what it says.
        /// </summary>
        /// <param name="exe">the tool to run</param>
        /// <param name="onLine">called on the worker thread for every line as it arrives (may be null)</param>
        /// <param name="args">the arguments of the tool</param>
        public static SetupResult Run(string exe, Action<SetupLine> onLine, params string[] args)
        {
            SetupResult r = new SetupResult();
            List<string> all = new List<string>();
            all.AddRange(args);
            all.Add("--lines");

            ProcessStartInfo si = Proc.StartInfo(exe, LineTool.JoinArgs(all), Path.GetDirectoryName(exe));
            using (Process p = new Process())
            {
                p.StartInfo = si;
                try { p.Start(); }
                catch (Exception ex)
                {
                    Add(r, onLine, "ERROR\t" + Loc.S(152, Path.GetFileName(exe), ex.Message));
                    r.ExitCode = -1; return r;
                }
                current = p;
                p.ErrorDataReceived += delegate(object s, DataReceivedEventArgs e)
                {
                    if (!string.IsNullOrEmpty(e.Data)) lock (r) Add(r, onLine, "ERROR\t" + e.Data);
                };
                p.BeginErrorReadLine();
                string line;
                while ((line = p.StandardOutput.ReadLine()) != null) lock (r) Add(r, onLine, line);
                p.WaitForExit();
                r.ExitCode = p.ExitCode;
                current = null;
            }
            return r;
        }

        /// <summary>Stops the running tool (Cancel).</summary>
        public static void Kill()
        {
            Process p = current;
            try { if (p != null && !p.HasExited) p.Kill(); } catch (InvalidOperationException) { } catch (System.ComponentModel.Win32Exception) { }
        }

        static void Add(SetupResult r, Action<SetupLine> onLine, string raw)
        {
            SetupLine l = LineTool.Parse(raw);   // the one parser, shared with the other tools
            r.Lines.Add(l);
            if (onLine != null) onLine(l);
        }

        // ---------------------------------------------------------------- the commands the window uses

        /// <summary>The installed packages, as the JSON that "wxrpkg list --json" writes.</summary>
        public static string ListJson(string root)
        {
            ProcessStartInfo si = Proc.StartInfo(PkgExe, LineTool.JoinArgs(new string[] { "--root", root, "list", "--json", "--all-users" }), Path.GetDirectoryName(PkgExe));
            using (Process p = new Process())
            {
                p.StartInfo = si;
                try { p.Start(); } catch (Exception) { return null; }
                string s = p.StandardOutput.ReadToEnd();
                p.StandardError.ReadToEnd();
                p.WaitForExit();
                return p.ExitCode == 0 ? s : null;
            }
        }

        /// <summary>Downloads and installs a free app from the Store (ProductId or PackageFamilyName).</summary>
        public static SetupResult Store(string root, string id, Action<SetupLine> onLine)
        {
            return Run(PkgExe, onLine, "--root", root, "store", id);
        }

        /// <summary>Installs one or more packages (.msix, .appxbundle, a folder...).</summary>
        public static SetupResult Add(string root, string[] paths, Action<SetupLine> onLine)
        {
            List<string> a = new List<string>();
            a.Add("--root"); a.Add(root); a.Add("add");
            a.AddRange(paths);
            return Run(PkgExe, onLine, a.ToArray());
        }

        /// <summary>Removes a package.</summary>
        public static SetupResult Remove(string root, string fullName, Action<SetupLine> onLine)
        {
            return Run(PkgExe, onLine, "--root", root, "remove", fullName);
        }

        /// <summary>Sets up (or removes) the runtime of GDK games.</summary>
        public static SetupResult Gdk(string root, Action<SetupLine> onLine)
        {
            return Run(PkgExe, onLine, "--root", root, "gdk");
        }

        /// <summary>Creates or refreshes the Start menu entries, the icons and the names of the apps.</summary>
        public static SetupResult Sync(string root, Action<SetupLine> onLine)
        {
            return Run(LauncherExe, onLine, "sync");
        }

        /// <summary>Starts an app by its AUMID.</summary>
        public static SetupResult Activate(string root, string aumid, Action<SetupLine> onLine)
        {
            return Run(LauncherExe, onLine, "activate", aumid);
        }
    }
}
