using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Reflection;
using System.Windows.Forms;

namespace WxrInstaller
{
    /// <summary>
    /// The two extra things the installer asks about when the installation is over: whether
    /// to install the app manager with the launcher, and which shortcuts to create.
    ///
    /// WHY THIS FILE EXISTS AND WHY IT USES REFLECTION
    /// The user asked for two things that must not change anything of the original installer:
    ///     - the setup wizard must ask about the Start menu and the taskbar shortcuts,
    ///     - the app manager must be installed with the launcher.
    /// The wizard's pages live in Main.Designer.cs and its logic in Main.cs, and those two
    /// files must not be touched.  So this file watches the wizard from the outside: it
    /// finds the TabControl and the "Done" page by name, and when the Done page is shown
    /// it asks the two questions.
    ///
    /// The watch is defensive on purpose: if any of the names change, or the reflection
    /// fails for any reason, nothing happens at all and the installer behaves exactly as
    /// it did before.  A missing extra feature must never break the installation.
    /// </summary>
    public static class InstallerExtras
    {
        static bool asked;

        /// <summary>
        /// Starts watching the wizard.  Called once, when the main window is shown.
        /// </summary>
        public static void Watch(Form wizardForm)
        {
            try
            {
                // the TabControl that holds the pages, and the page that says "it is over"
                FieldInfo fw = wizardForm.GetType().GetField("wizard", BindingFlags.Instance | BindingFlags.NonPublic);
                FieldInfo fp = wizardForm.GetType().GetField("pageDone", BindingFlags.Instance | BindingFlags.NonPublic);
                if (fw == null || fp == null) return;
                object wizard = fw.GetValue(wizardForm);
                object done = fp.GetValue(wizardForm);
                if (!(wizard is TabControl) || !(done is TabPage)) return;

                Timer t = new Timer();
                t.Interval = 400;
                t.Tick += delegate
                {
                    try
                    {
                        if (((TabControl)wizard).SelectedTab == (TabPage)done && !asked)
                        {
                            asked = true; t.Stop(); t.Dispose();
                            Ask(wizardForm);
                        }
                    }
                    catch (Exception) { t.Stop(); t.Dispose(); }
                };
                t.Start();
            }
            catch (Exception) { }   // the installer keeps working without the extras
        }

        /// <summary>
        /// The question: install the app manager, and which shortcuts to create.
        /// </summary>
        static void Ask(Form owner)
        {
            try
            {
                using (ShortcutOptions d = new ShortcutOptions())
                {
                    d.ShowDialog(owner);
                    if (!d.Accepted) return;
                    Install(owner, d.WantManager, d.WantStartMenu, d.WantTaskbar);
                }
            }
            catch (Exception) { }
        }

        /// <summary>
        /// Copies the app manager into the installation and makes the shortcuts.
        ///
        /// The app manager is not a second .exe: it is this same program.  So what is
        /// installed is this program itself, in &lt;root&gt;\Setup, next to the setup program,
        /// and the shortcuts point at it with the /apps argument.
        /// </summary>
        static void Install(Form owner, bool wantManager, bool wantStartMenu, bool wantTaskbar)
        {
            if (!wantManager) return;
            List<string> problems = new List<string>();
            try
            {
                string root = ResolveRoot();
                if (string.IsNullOrEmpty(root))
                {
                    ShowError(owner, Loc.S(158), Loc.S(159));
                    return;
                }

                string setupDir = Path.Combine(root, "Setup");
                Directory.CreateDirectory(setupDir);

                // THIS PROGRAM, not its folder.  Application.StartupPath is the FOLDER the
                // program runs from and it ends with a backslash, so using it as the source
                // of a file copy copies a directory and fails with "access denied".
                // Application.ExecutablePath is the file itself.
                string me = Path.GetFullPath(Application.ExecutablePath);

                // the app manager is this very program: copy it (and its config) next to the
                // setup program so the shortcuts can point at it.
                string target = Path.Combine(setupDir, "WxrApps.exe");
                if (!SameFile(me, target))
                {
                    try
                    {
                        File.Copy(me, target, true);
                        string cfg = me + ".config";
                        if (File.Exists(cfg)) File.Copy(cfg, target + ".config", true);
                    }
                    catch (Exception ex)
                    {
                        problems.Add(Path.GetFileName(target) + ": " + ex.Message);
                    }
                }
                // when the program already IS the installed one (a repair from <root>\Setup)
                // there is nothing to copy and the shortcut can point at the file that is
                // already there.

                // the tools it uses have to be where it can find them: <root>\Layer
                string layer = Path.Combine(root, "Layer");
                if (!Directory.Exists(layer)) Directory.CreateDirectory(layer);
                CopyIfMissing(FindTool("wxrpkg.exe"), Path.Combine(layer, "wxrpkg.exe"), problems);
                CopyIfMissing(FindTool("wxr.exe"), Path.Combine(layer, "wxr.exe"), problems);

                string[] made = Launcher.CreateShortcuts(wantStartMenu, wantTaskbar, target, problems);

                if (problems.Count > 0)
                {
                    ShowError(owner, Loc.S(66), string.Join("\n", problems.ToArray()));
                    return;
                }
                string msg = Loc.S(104);
                if (made.Length > 0) msg += "\n\n" + string.Join("\n", made);
                if (wantStartMenu || wantTaskbar) msg += "\n\n" + Loc.S(146);
                MessageBox.Show(owner, msg, Loc.S(2), MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
            catch (Exception ex)
            {
                ShowError(owner, Loc.S(66), ex.Message);
            }
        }

        /// <summary>
        /// The WXR environment this installation belongs to.
        ///
        /// The wizard knows where it installed; this program is started from the bundle
        /// (a folder in the user's Desktop) and the bundle is NOT the environment, so the
        /// folder the program runs from cannot be used as the root.  The rules, in order:
        ///   1 the registry, written by wxrsetup when the environment is created,
        ///   2 the WXR_ROOT environment variable,
        ///   3 &lt;root&gt;\Setup, when this program runs from an installed copy,
        ///   4 C:\WXR, the default the tools use.
        /// </summary>
        static string ResolveRoot()
        {
            string r = AppTool.WxrRoot();
            if (!string.IsNullOrEmpty(r) && Launcher.IsInstalled(r)) return r;

            // this program runs from <root>\Setup: that is the root
            string me = Path.GetFullPath(Application.StartupPath).TrimEnd('\\');
            if (string.Equals(Path.GetFileName(me), "Setup", StringComparison.OrdinalIgnoreCase))
            {
                string parent = Path.GetDirectoryName(me);
                if (!string.IsNullOrEmpty(parent) && Launcher.IsInstalled(parent)) return parent;
            }
            return r;
        }

        /// <summary>Two paths that point at the same file.</summary>
        static bool SameFile(string a, string b)
        {
            if (string.IsNullOrEmpty(a) || string.IsNullOrEmpty(b)) return false;
            try
            {
                return string.Equals(Path.GetFullPath(a).TrimEnd('\\'), Path.GetFullPath(b).TrimEnd('\\'), StringComparison.OrdinalIgnoreCase);
            }
            catch (Exception) { return false; }
        }

        /// <summary>The error the user sees: a short sentence and the technical detail.</summary>
        static void ShowError(Form owner, string title, string detail)
        {
            MessageBox.Show(owner, title + "\n\n" + detail, Loc.S(2), MessageBoxButtons.OK, MessageBoxIcon.Warning);
        }

        /// <summary>
        /// Where a tool is in the bundle.  The release puts the setup program at the top and
        /// the tools in the layer\ folder next to it, so both places are looked at.
        /// </summary>
        static string FindTool(string name)
        {
            string here = Path.Combine(Application.StartupPath, name);
            if (File.Exists(here)) return here;
            string inLayer = Path.Combine(Path.Combine(Application.StartupPath, "layer"), name);
            if (File.Exists(inLayer)) return inLayer;
            return null;   // not found: the caller says so
        }

        /// <summary>
        /// Copies a tool to the installation.  A tool that is already there is left alone,
        /// and a tool that cannot be copied is reported instead of being ignored.
        /// </summary>
        static void CopyIfMissing(string from, string to, List<string> problems)
        {
            if (string.IsNullOrEmpty(from) || !File.Exists(from)) return;   // nothing to copy: not a problem
            try
            {
                if (!File.Exists(to)) File.Copy(from, to, true);
            }
            catch (Exception ex)
            {
                problems.Add(Path.GetFileName(to) + ": " + ex.Message);
            }
        }
    }

    /// <summary>
    /// The dialog that asks the two questions.  Both checkboxes are independent: the user
    /// can pick the Start menu, the taskbar, both or none.
    /// </summary>
    public class ShortcutOptions : Form
    {
        public bool Accepted;
        public bool WantManager, WantStartMenu, WantTaskbar;

        CheckBox cbManager, cbStart, cbTaskbar;

        public ShortcutOptions()
        {
            Loc.Detect();
            Text = Loc.S(154);
            FormBorderStyle = FormBorderStyle.FixedDialog;
            StartPosition = FormStartPosition.CenterParent;
            ClientSize = new Size(440, 190);
            Font = SystemFonts.MessageBoxFont;
            MinimizeBox = false; MaximizeBox = false;

            Label title = new Label();
            title.Text = Loc.S(154);
            title.Font = new Font(Font.FontFamily, 12f, FontStyle.Bold);
            title.AutoSize = true;
            title.Location = new Point(14, 14);
            Controls.Add(title);

            cbManager = new CheckBox();
            cbManager.Text = Loc.S(136);
            cbManager.Checked = true;
            cbManager.AutoSize = true;
            cbManager.Location = new Point(16, 48);
            Controls.Add(cbManager);

            Label sub = new Label();
            sub.Text = Loc.S(138);
            sub.ForeColor = SystemColors.GrayText;
            sub.AutoSize = true;
            sub.Location = new Point(34, 70);
            Controls.Add(sub);

            Label what = new Label();
            what.Text = Loc.S(140);
            what.ForeColor = SystemColors.GrayText;
            what.AutoSize = true;
            what.Location = new Point(16, 94);
            Controls.Add(what);

            cbStart = new CheckBox();
            cbStart.Text = Loc.S(98);
            cbStart.Checked = true;
            cbStart.AutoSize = true;
            cbStart.Location = new Point(16, 114);
            Controls.Add(cbStart);

            cbTaskbar = new CheckBox();
            cbTaskbar.Text = Loc.S(100);
            cbTaskbar.Checked = false;
            cbTaskbar.AutoSize = true;
            cbTaskbar.Location = new Point(16, 138);
            Controls.Add(cbTaskbar);

            Button ok = new Button();
            ok.Text = Loc.S(156);
            ok.Width = 100; ok.Height = 26;
            ok.Location = new Point(222, 154);
            ok.Click += delegate { Accept(); };
            Controls.Add(ok);

            Button no = new Button();
            no.Text = Loc.S(52);
            no.Width = 100; no.Height = 26;
            no.Location = new Point(326, 154);
            no.Click += delegate { Accepted = false; Close(); };
            Controls.Add(no);

            AcceptButton = ok;
            CancelButton = no;
        }

        void Accept()
        {
            WantManager = cbManager.Checked;
            WantStartMenu = cbStart.Checked;
            WantTaskbar = cbTaskbar.Checked;
            Accepted = true;
            Close();
        }
    }
}
