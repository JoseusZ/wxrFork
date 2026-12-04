using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Text;
using System.Threading;
using System.Windows.Forms;

namespace WxrInstaller
{
    /// <summary>
    /// The app manager: one window with a tab for each thing the command line tools can do.
    ///
    /// WHAT THIS WINDOW IS
    /// A thin face over the WXR command line tools.  Every button here runs a command that
    /// already exists and shows what it answered.  There is no knowledge of how an app is
    /// installed, of how a package is deployed or of how a shortcut is made in this file: that
    /// all lives in wxrpkg.exe and wxr.exe, where it is tested.
    ///
    /// THE TABS
    ///     Apps          the installed packages            (wxrpkg list --json)
    ///     Store         download a free Store app         (wxrpkg store --lines)
    ///     Install       install a .msix / .appxbundle      (wxrpkg add --lines)
    ///     Shortcuts     the Start menu entries             (wxr sync --lines)
    ///     Run           start an app                       (wxr activate --lines)
    ///     Diagnostics   why an app failed                  (failures.log)
    ///     Uninstall     remove an app                      (wxrpkg remove --lines)
    ///
    /// THE TWO RULES OF THIS FILE
    ///     1. No business logic: the tools do the work.
    ///     2. No console text: every message the user sees is a sentence, and the raw output
    ///        of the tool is always there under "Show technical details".
    /// </summary>
    public class AppsForm : Form
    {
        readonly string root;
        TabControl tabs;
        Label status;                 // the line at the bottom: what is happening
        ProgressBar bar;              // the progress of the running command
        Button cancel;                // stops it
        Button btnDetails;            // shows or hides the raw output
        TextBox details;              // the raw output, for the "technical details" box
        bool detailsVisible;

        // the apps list
        ListView list;                // the installed packages
        ColumnHeader colName, colPub, colVer, colArch, colStatus;

        // the store
        TextBox boxStoreId; Button btnStore;
        // install
        TextBox boxInstallPath; Button btnInstall; Button btnBrowse;
        // shortcuts
        Button btnSync;
        // run
        ComboBox boxAumid; Button btnRun;
        // diagnostics
        ListView listFail; Button btnRefreshFail;
        // uninstall
        ListView listRemove; Button btnUninstall;

        public AppsForm(string root)
        {
            this.root = root;
            Build();
            RefreshApps();
        }

        // ---------------------------------------------------------------- the window

        void Build()
        {
            Text = Loc.S(2);
            ClientSize = new Size(760, 520);
            MinimumSize = new Size(700, 460);
            StartPosition = FormStartPosition.CenterScreen;
            Font = SystemFonts.MessageBoxFont;

            tabs = new TabControl();
            tabs.Dock = DockStyle.Fill;
            tabs.Padding = new Point(12, 6);
            tabs.TabPages.Add(PageApps());
            tabs.TabPages.Add(PageStore());
            tabs.TabPages.Add(PageInstall());
            tabs.TabPages.Add(PageShortcuts());
            tabs.TabPages.Add(PageRun());
            tabs.TabPages.Add(PageDiagnostics());
            tabs.TabPages.Add(PageUninstall());
            Controls.Add(tabs);

            status = new Label();
            status.Dock = DockStyle.Bottom;
            status.Height = 20;
            status.TextAlign = ContentAlignment.MiddleLeft;
            status.Text = Loc.S(50);

            bar = new ProgressBar();
            bar.Dock = DockStyle.Bottom;
            bar.Height = 14;
            bar.Style = ProgressBarStyle.Continuous;
            bar.Visible = false;

            cancel = new Button();
            cancel.Dock = DockStyle.Bottom;
            cancel.Height = 26;
            cancel.Text = Loc.S(52);
            cancel.Visible = false;
            cancel.Click += delegate { AppTool.Kill(); };

            details = new TextBox();
            details.Multiline = true;
            details.ReadOnly = true;
            details.ScrollBars = ScrollBars.Both;
            details.Dock = DockStyle.Bottom;
            details.Height = 110;
            details.Visible = false;
            details.Font = new Font(FontFamily.GenericMonospace, 8.25f);

            // the toggle: the raw output is always available, but out of the way
            btnDetails = new Button();
            btnDetails.Dock = DockStyle.Bottom;
            btnDetails.Height = 22;
            btnDetails.Text = Loc.S(58);
            btnDetails.Visible = false;
            btnDetails.Click += delegate { ToggleDetails(); };

            Controls.Add(details);
            Controls.Add(btnDetails);
            Controls.Add(cancel);
            Controls.Add(bar);
            Controls.Add(status);
        }

        /// <summary>Shows or hides the raw output of the last command.</summary>
        void ToggleDetails()
        {
            detailsVisible = !detailsVisible;
            details.Visible = detailsVisible;
            btnDetails.Text = detailsVisible ? Loc.S(56) : Loc.S(58);
        }

        static Label Title(string text)
        {
            Label l = new Label();
            l.Text = text;
            l.Font = new Font(SystemFonts.MessageBoxFont.FontFamily, 13f, FontStyle.Bold);
            l.AutoSize = true;
            l.Location = new Point(12, 10);
            return l;
        }

        static Label Hint(string text)
        {
            Label l = new Label();
            l.Text = text;
            l.AutoSize = true;
            l.ForeColor = SystemColors.GrayText;
            l.Location = new Point(12, 36);
            return l;
        }

        // ---------------------------------------------------------------- Apps

        TabPage PageApps()
        {
            TabPage p = new TabPage(Loc.S(4));
            p.Padding = new Padding(8);

            list = new ListView();
            list.Dock = DockStyle.Fill;
            list.View = View.Details;
            list.FullRowSelect = true;
            list.HideSelection = false;
            list.MultiSelect = false;
            list.Columns.Add(colName = new ColumnHeader(Loc.S(18)) { Width = 190 });
            list.Columns.Add(colPub = new ColumnHeader(Loc.S(20)) { Width = 150 });
            list.Columns.Add(colVer = new ColumnHeader(Loc.S(22)) { Width = 110 });
            list.Columns.Add(colArch = new ColumnHeader(Loc.S(24)) { Width = 90 });
            list.Columns.Add(colStatus = new ColumnHeader(Loc.S(26)) { Width = 160 });
            list.DoubleClick += delegate { RunSelected(); };
            p.Controls.Add(list);

            Button b = new Button();
            b.Text = Loc.S(32);
            b.Width = 110;
            b.Height = 26;
            b.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            b.Location = new Point(10, 8);
            b.Click += delegate { RefreshApps(); };
            Panel bar2 = new Panel();
            bar2.Dock = DockStyle.Bottom;
            bar2.Height = 42;
            bar2.Controls.Add(b);
            p.Controls.Add(bar2);

            Label h = Hint(Loc.S(110));
            h.Dock = DockStyle.Top;
            h.Height = 20;
            p.Controls.Add(h);
            return p;
        }

        // ---------------------------------------------------------------- Store

        TabPage PageStore()
        {
            TabPage p = new TabPage(Loc.S(6));
            p.Padding = new Padding(8);

            Label t = Title(Loc.S(150));
            p.Controls.Add(t);
            p.Controls.Add(Hint(Loc.S(36)));

            boxStoreId = new TextBox();
            boxStoreId.Location = new Point(12, 70);
            boxStoreId.Width = 340;
            boxStoreId.Font = new Font(FontFamily.GenericMonospace, 9f);
            p.Controls.Add(boxStoreId);

            btnStore = new Button();
            btnStore.Text = Loc.S(34);
            btnStore.Location = new Point(360, 69);
            btnStore.Width = 110;
            btnStore.Height = 23;
            btnStore.Click += delegate { DoStore(); };
            p.Controls.Add(btnStore);

            // the apps of the environment are a good source of family names
            Button b = new Button();
            b.Text = Loc.S(4);
            b.Location = new Point(12, 104);
            b.Width = 110;
            b.Height = 23;
            b.Click += delegate { SuggestFamily(); };
            p.Controls.Add(b);
            return p;
        }

        // ---------------------------------------------------------------- Install

        TabPage PageInstall()
        {
            TabPage p = new TabPage(Loc.S(8));
            p.Padding = new Padding(8);

            p.Controls.Add(Title(Loc.S(8)));
            p.Controls.Add(Hint(Loc.S(38)));

            boxInstallPath = new TextBox();
            boxInstallPath.Location = new Point(12, 70);
            boxInstallPath.Width = 440;
            p.Controls.Add(boxInstallPath);

            btnBrowse = new Button();
            btnBrowse.Text = "...";
            btnBrowse.Location = new Point(456, 69);
            btnBrowse.Width = 32;
            btnBrowse.Height = 23;
            btnBrowse.Click += delegate { Browse(); };
            p.Controls.Add(btnBrowse);

            btnInstall = new Button();
            btnInstall.Text = Loc.S(8);
            btnInstall.Location = new Point(12, 104);
            btnInstall.Width = 110;
            btnInstall.Height = 26;
            btnInstall.Click += delegate { DoInstall(); };
            p.Controls.Add(btnInstall);
            return p;
        }

        // ---------------------------------------------------------------- Shortcuts

        TabPage PageShortcuts()
        {
            TabPage p = new TabPage(Loc.S(10));
            p.Padding = new Padding(8);

            p.Controls.Add(Title(Loc.S(10)));
            p.Controls.Add(Hint(Loc.S(76)));

            btnSync = new Button();
            btnSync.Text = Loc.S(40);
            btnSync.Location = new Point(12, 70);
            btnSync.Width = 200;
            btnSync.Height = 28;
            btnSync.Click += delegate { DoSync(); };
            p.Controls.Add(btnSync);
            return p;
        }

        // ---------------------------------------------------------------- Run

        TabPage PageRun()
        {
            TabPage p = new TabPage(Loc.S(12));
            p.Padding = new Padding(8);

            p.Controls.Add(Title(Loc.S(12)));
            p.Controls.Add(Hint(Loc.S(64)));

            boxAumid = new ComboBox();
            boxAumid.Location = new Point(12, 70);
            boxAumid.Width = 440;
            boxAumid.DropDownStyle = ComboBoxStyle.DropDown;
            p.Controls.Add(boxAumid);

            btnRun = new Button();
            btnRun.Text = Loc.S(96);
            btnRun.Location = new Point(12, 104);
            btnRun.Width = 110;
            btnRun.Height = 26;
            btnRun.Click += delegate { DoRun(); };
            p.Controls.Add(btnRun);
            return p;
        }

        // ---------------------------------------------------------------- Diagnostics

        TabPage PageDiagnostics()
        {
            TabPage p = new TabPage(Loc.S(14));
            p.Padding = new Padding(8);

            listFail = new ListView();
            listFail.Dock = DockStyle.Fill;
            listFail.View = View.Details;
            listFail.FullRowSelect = true;
            listFail.GridLines = true;
            listFail.Columns.Add(new ColumnHeader(Loc.S(50)) { Width = 140 });
            listFail.Columns.Add(new ColumnHeader(Loc.S(4)) { Width = 170 });
            listFail.Columns.Add(new ColumnHeader(Loc.S(18)) { Width = 220 });
            listFail.Columns.Add(new ColumnHeader(Loc.S(46)) { Width = 380 });
            p.Controls.Add(listFail);

            btnRefreshFail = new Button();
            btnRefreshFail.Text = Loc.S(32);
            btnRefreshFail.Width = 110;
            btnRefreshFail.Height = 26;
            btnRefreshFail.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            btnRefreshFail.Location = new Point(10, 8);
            btnRefreshFail.Click += delegate { ReadFailures(); };
            Panel bar2 = new Panel();
            bar2.Dock = DockStyle.Bottom;
            bar2.Height = 42;
            bar2.Controls.Add(btnRefreshFail);
            p.Controls.Add(bar2);
            return p;
        }

        // ---------------------------------------------------------------- Uninstall

        TabPage PageUninstall()
        {
            TabPage p = new TabPage(Loc.S(16));
            p.Padding = new Padding(8);

            listRemove = new ListView();
            listRemove.Dock = DockStyle.Fill;
            listRemove.View = View.Details;
            listRemove.FullRowSelect = true;
            listRemove.MultiSelect = false;
            listRemove.Columns.Add(new ColumnHeader(Loc.S(18)) { Width = 220 });
            listRemove.Columns.Add(new ColumnHeader(Loc.S(22)) { Width = 120 });
            listRemove.Columns.Add(new ColumnHeader(Loc.S(26)) { Width = 130 });
            p.Controls.Add(listRemove);

            btnUninstall = new Button();
            btnUninstall.Text = Loc.S(16);
            btnUninstall.Width = 110;
            btnUninstall.Height = 26;
            btnUninstall.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            btnUninstall.Location = new Point(10, 8);
            btnUninstall.Click += delegate { DoUninstall(); };
            Panel bar2 = new Panel();
            bar2.Dock = DockStyle.Bottom;
            bar2.Height = 42;
            bar2.Controls.Add(btnUninstall);
            p.Controls.Add(bar2);
            return p;
        }

        // ---------------------------------------------------------------- the commands

        void Ui(MethodInvoker m)
        {
            try { if (!IsDisposed && IsHandleCreated) BeginInvoke(m); } catch (InvalidOperationException) { }
        }

        void SetButtons(bool on)
        {
            if (btnStore != null) btnStore.Enabled = on;
            if (btnInstall != null) btnInstall.Enabled = on;
            if (btnSync != null) btnSync.Enabled = on;
            if (btnRun != null) btnRun.Enabled = on;
            if (btnUninstall != null) btnUninstall.Enabled = on;
        }

        /// <summary>
        /// Shows a message to the user, in a sentence.  The raw output of the tool is kept
        /// in the "technical details" box, which the user can open if they want to know more.
        /// </summary>
        void Say(string title, string friendly, SetupResult r)
        {
            status.Text = friendly;
            details.Text = RawText(r);
            btnDetails.Visible = details.Text.Length > 0;
            if (!detailsVisible && details.Visible) { details.Visible = false; }
            MessageBox.Show(this, friendly, title, MessageBoxButtons.OK,
                r != null && !r.Ok ? MessageBoxIcon.Warning : MessageBoxIcon.Information);
        }

        static string RawText(SetupResult r)
        {
            if (r == null) return "";
            StringBuilder b = new StringBuilder();
            foreach (SetupLine l in r.Lines) b.AppendLine(l.Kind + "\t" + l.Text);
            return b.ToString().TrimEnd();
        }

        // ---------------------------------------------------------------- Apps: the list

        class Pkg
        {
            public string Name, Publisher, Version, Arch, FullName, Family, Location, Status = "Ok";
            public bool Framework, Resource;
        }

        List<Pkg> pkgs = new List<Pkg>();

        void RefreshApps()
        {
            status.Text = Loc.S(108);
            ThreadPool.QueueUserWorkItem(delegate
            {
                string json = AppTool.ListJson(root);
                List<Pkg> found = ParseList(json);
                Ui(delegate
                {
                    pkgs = found;
                    FillList();
                    FillRemoveList();
                    FillAumid();
                    status.Text = "";
                });
            });
        }

        /// <summary>
        /// Reads the JSON of "wxrpkg list --json".  A small reader is used instead of a JSON
        /// library because .NET 3.5 has none, and because the schema is fixed and known.
        /// </summary>
        static List<Pkg> ParseList(string json)
        {
            List<Pkg> r = new List<Pkg>();
            if (string.IsNullOrEmpty(json)) return r;
            int i = 0;
            while (true)
            {
                int a = json.IndexOf('{', i);
                if (a < 0) break;
                int b = json.IndexOf('}', a);
                if (b < 0) break;
                string obj = json.Substring(a + 1, b - a - 1);
                i = b + 1;
                if (obj.IndexOf("PackageFullName", StringComparison.Ordinal) < 0) continue;
                Pkg p = new Pkg();
                p.Name = Str(obj, "Name");
                p.Publisher = Str(obj, "Publisher");
                p.Version = Str(obj, "Version");
                p.Arch = Str(obj, "Architecture");
                p.FullName = Str(obj, "PackageFullName");
                p.Family = Str(obj, "PackageFamilyName");
                p.Location = Str(obj, "InstallLocation");
                p.Status = Str(obj, "Status");
                p.Framework = Bool(obj, "IsFramework");
                p.Resource = Bool(obj, "IsResourcePackage");
                r.Add(p);
            }
            return r;
        }

        static string Str(string obj, string key)
        {
            string k = "\"" + key + "\"";
            int a = obj.IndexOf(k, StringComparison.Ordinal);
            if (a < 0) return "";
            a = obj.IndexOf(':', a + k.Length);
            if (a < 0) return "";
            a++;
            while (a < obj.Length && (obj[a] == ' ' || obj[a] == '"')) a++;
            int b = obj.IndexOf('"', a);
            if (b < 0) return "";
            return obj.Substring(a, b - a);
        }

        static bool Bool(string obj, string key)
        {
            string k = "\"" + key + "\"";
            int a = obj.IndexOf(k, StringComparison.Ordinal);
            if (a < 0) return false;
            a = obj.IndexOf(':', a + k.Length);
            if (a < 0) return false;
            return obj.Substring(a).TrimStart().StartsWith("true", StringComparison.OrdinalIgnoreCase);
        }

        void FillList()
        {
            list.BeginUpdate();
            list.Items.Clear();
            foreach (Pkg p in pkgs)
            {
                if (p.Framework || p.Resource) continue;      // only the apps the user can launch
                ListViewItem it = new ListViewItem(p.Name);
                it.SubItems.Add(p.Publisher);
                it.SubItems.Add(p.Version);
                it.SubItems.Add(p.Arch);
                it.SubItems.Add(Loc.S(28));                    // installed
                it.Tag = p;
                list.Items.Add(it);
            }
            list.EndUpdate();
        }

        void FillRemoveList()
        {
            listRemove.BeginUpdate();
            listRemove.Items.Clear();
            foreach (Pkg p in pkgs)
            {
                if (p.Framework || p.Resource) continue;
                ListViewItem it = new ListViewItem(p.Name);
                it.SubItems.Add(p.Version);
                it.SubItems.Add(Loc.S(28));
                it.Tag = p;
                listRemove.Items.Add(it);
            }
            listRemove.EndUpdate();
        }

        void FillAumid()
        {
            boxAumid.Items.Clear();
            foreach (Pkg p in pkgs)
            {
                if (p.Framework || p.Resource) continue;
                if (!string.IsNullOrEmpty(p.Family)) boxAumid.Items.Add(p.Family + "!App");
            }
        }

        // ---------------------------------------------------------------- the commands, one by one

        void DoStore()
        {
            string id = boxStoreId.Text.Trim();
            if (id.Length == 0) { status.Text = Loc.S(36); return; }
            bar.Visible = true; bar.Style = ProgressBarStyle.Marquee; cancel.Visible = true;
            status.Text = Loc.S(90);
            SetButtons(false);
            ThreadPool.QueueUserWorkItem(delegate
            {
                SetupResult r = AppTool.Store(root, id, OnLine);
                Ui(delegate
                {
                    bar.Visible = false; cancel.Visible = false; SetButtons(true);
                    if (r.Ok) { RefreshApps(); status.Text = Loc.S(90); }
                    Say(Loc.S(6), r.Ok ? Loc.S(90) : Loc.S(66), r);
                });
            });
        }

        void SuggestFamily()
        {
            if (list.Items.Count == 0) { status.Text = Loc.S(78); return; }
            ListViewItem it = list.SelectedItems.Count > 0 ? list.SelectedItems[0] : list.Items[0];
            Pkg p = it.Tag as Pkg;
            if (p != null && !string.IsNullOrEmpty(p.Family)) boxStoreId.Text = p.Family;
        }

        void Browse()
        {
            using (OpenFileDialog d = new OpenFileDialog())
            {
                d.Title = Loc.S(60);
                d.Filter = "Packages (*.msix;*.appx;*.msixbundle;*.appxbundle)|*.msix;*.appx;*.msixbundle;*.appxbundle|All files (*.*)|*.*";
                d.Multiselect = true;
                if (d.ShowDialog(this) == DialogResult.OK)
                {
                    if (d.FileNames.Length == 1) boxInstallPath.Text = d.FileNames[0];
                    else boxInstallPath.Text = string.Join(";", d.FileNames);
                }
            }
        }

        void DoInstall()
        {
            string raw = boxInstallPath.Text.Trim();
            if (raw.Length == 0) { status.Text = Loc.S(60); return; }
            string[] paths = raw.Split(new char[] { ';' }, StringSplitOptions.RemoveEmptyEntries);
            bar.Visible = true; bar.Style = ProgressBarStyle.Marquee; cancel.Visible = true;
            status.Text = Loc.S(86);
            SetButtons(false);
            ThreadPool.QueueUserWorkItem(delegate
            {
                SetupResult r = AppTool.Add(root, paths, OnLine);
                Ui(delegate
                {
                    bar.Visible = false; cancel.Visible = false; SetButtons(true);
                    if (r.Ok) { RefreshApps(); status.Text = Loc.S(86); }
                    Say(Loc.S(8), r.Ok ? Loc.S(86) : Loc.S(66), r);
                });
            });
        }

        void DoSync()
        {
            bar.Visible = true; bar.Style = ProgressBarStyle.Marquee; cancel.Visible = true;
            status.Text = Loc.S(92);
            SetButtons(false);
            ThreadPool.QueueUserWorkItem(delegate
            {
                SetupResult r = AppTool.Sync(root, OnLine);
                Ui(delegate
                {
                    bar.Visible = false; cancel.Visible = false; SetButtons(true);
                    Say(Loc.S(10), r.Ok ? Loc.S(92) : Loc.S(66), r);
                });
            });
        }

        void DoRun()
        {
            string aumid = boxAumid.Text.Trim();
            if (aumid.Length == 0) { status.Text = Loc.S(64); return; }
            bar.Visible = true; bar.Style = ProgressBarStyle.Marquee; cancel.Visible = true;
            status.Text = Loc.S(82);
            SetButtons(false);
            ThreadPool.QueueUserWorkItem(delegate
            {
                SetupResult r = AppTool.Activate(root, aumid, OnLine);
                Ui(delegate
                {
                    bar.Visible = false; cancel.Visible = false; SetButtons(true);
                    Say(Loc.S(12), r.Ok ? Loc.S(82) : Loc.S(84), r);
                });
            });
        }

        void RunSelected()
        {
            if (list.SelectedItems.Count == 0) return;
            Pkg p = list.SelectedItems[0].Tag as Pkg;
            if (p == null || string.IsNullOrEmpty(p.Family)) return;
            boxAumid.Text = p.Family + "!App";
            tabs.SelectedTab = tabs.TabPages[4];      // the Run tab
        }

        void DoUninstall()
        {
            if (listRemove.SelectedItems.Count == 0) { status.Text = Loc.S(62); return; }
            Pkg p = listRemove.SelectedItems[0].Tag as Pkg;
            if (p == null || string.IsNullOrEmpty(p.FullName)) return;
            bar.Visible = true; bar.Style = ProgressBarStyle.Marquee; cancel.Visible = true;
            status.Text = Loc.S(88);
            SetButtons(false);
            ThreadPool.QueueUserWorkItem(delegate
            {
                SetupResult r = AppTool.Remove(root, p.FullName, OnLine);
                Ui(delegate
                {
                    bar.Visible = false; cancel.Visible = false; SetButtons(true);
                    if (r.Ok) { RefreshApps(); status.Text = Loc.S(88); }
                    Say(Loc.S(16), r.Ok ? Loc.S(88) : Loc.S(66), r);
                });
            });
        }

        /// <summary>Shows what a command says while it runs (called on the worker thread).</summary>
        void OnLine(SetupLine l)
        {
            if (l.Kind == "PROGRESS") Ui(delegate { status.Text = l.Text; });
        }

        // ---------------------------------------------------------------- Diagnostics: failures.log

        void ReadFailures()
        {
            listFail.BeginUpdate();
            listFail.Items.Clear();
            string path = Path.Combine(root, @"Logs\failures.log");
            try
            {
                if (File.Exists(path))
                {
                    foreach (string line in File.ReadAllLines(path))
                    {
                        if (line.Trim().Length == 0) continue;
                        // <timestamp>\tapp=..\taumid=..\texe=..\tphase=..\thr=..\tdetail=..
                        string[] f = line.Split('\t');
                        ListViewItem it = new ListViewItem(Field(f, 0));
                        it.SubItems.Add(Field(f, 1));      // the app
                        it.SubItems.Add(Field(f, 2));      // the aumid
                        it.SubItems.Add(Field(f, 6));      // the detail: why it failed
                        listFail.Items.Add(it);
                    }
                }
            }
            catch (Exception) { }
            listFail.EndUpdate();
            if (listFail.Items.Count == 0) status.Text = Loc.S(48);
        }

        /// <summary>The value of a "key=value" field of a failures.log line.</summary>
        static string Field(string[] f, int index)
        {
            // the line is: <timestamp>\tapp=..\taumid=..\texe=..\tphase=..\thr=..\tdetail=..
            if (index >= f.Length) return "";
            string s = f[index];
            int eq = s.IndexOf('=');
            return eq >= 0 ? s.Substring(eq + 1) : s;
        }
    }
}
