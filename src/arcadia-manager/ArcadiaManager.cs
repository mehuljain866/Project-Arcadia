using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Net;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ArcadiaManager
{
    public class MainForm : Form
    {
        private const string RepoOwner = "mehuljain866";
        private const string RepoName = "Project-Arcadia";
        private const string RepoUrl = "https://github.com/" + RepoOwner + "/" + RepoName;
        private const string ReleasesUrl = RepoUrl + "/releases/latest";
        private const string ApiReleaseUrl = "https://api.github.com/repos/" + RepoOwner + "/" + RepoName + "/releases/latest";
        private const string RawInstallerBase = "https://raw.githubusercontent.com/" + RepoOwner + "/" + RepoName + "/main/more/installer/";

        private readonly string _exeDir;
        private bool _dark = true;

        private Panel _headerPanel;
        private Label _titleLabel;
        private Label _subLabel;
        private Label _statusLocal;
        private Label _statusRemote;
        private Button _themeBtn;
        private RichTextBox _logBox;
        private Panel _bodyPanel;
        private Panel _groupOs;
        private Panel _groupCard;
        private Panel _groupTools;
        private Button[] _actionBtns;

        public MainForm()
        {
            _exeDir = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\', '/');
            ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;

            Text = "Arcadia OS Manager";
            Size = new Size(820, 620);
            MinimumSize = new Size(760, 560);
            StartPosition = FormStartPosition.CenterScreen;
            Font = new Font("Segoe UI", 9.5f, FontStyle.Regular);
            Icon = CreateAppIcon();

            BuildUi();
            ApplyTheme();
            CheckEnvironment();
            FetchLatestReleaseAsync();
        }

        private Icon CreateAppIcon()
        {
            Bitmap bmp = new Bitmap(32, 32);
            using (Graphics g = Graphics.FromImage(bmp))
            {
                g.SmoothingMode = SmoothingMode.AntiAlias;
                g.Clear(Color.Transparent);
                using (Brush b = new SolidBrush(Color.FromArgb(24, 28, 36)))
                    g.FillRectangle(b, 5, 2, 22, 28);
                using (Pen p = new Pen(Color.FromArgb(10, 185, 230), 2f))
                    g.DrawRectangle(p, 5, 2, 22, 28);
                using (Brush sb = new SolidBrush(Color.FromArgb(10, 185, 230)))
                    g.FillRectangle(sb, 9, 6, 14, 10);
                using (Brush rb = new SolidBrush(Color.FromArgb(230, 0, 18)))
                    g.FillEllipse(rb, 19, 20, 5, 5);
                using (Brush gb = new SolidBrush(Color.FromArgb(220, 225, 235)))
                    g.FillRectangle(gb, 8, 21, 6, 2);
            }
            return Icon.FromHandle(bmp.GetHicon());
        }

        private void BuildUi()
        {
            // Header
            _headerPanel = new Panel { Dock = DockStyle.Top, Height = 82 };
            Panel accentStrip = new Panel { Dock = DockStyle.Left, Width = 6, BackColor = Color.FromArgb(230, 0, 18) };
            _titleLabel = new Label
            {
                Text = "Arcadia OS Manager",
                Font = new Font("Segoe UI", 17f, FontStyle.Bold),
                Location = new Point(24, 14),
                AutoSize = true
            };
            _subLabel = new Label
            {
                Text = "Portable R36S V2.7 tool  |  Install, update safely, manage SD cards, and sync covers",
                Font = new Font("Segoe UI", 9f, FontStyle.Regular),
                Location = new Point(26, 48),
                AutoSize = true
            };
            _themeBtn = new Button
            {
                Text = "Light",
                Width = 78,
                Height = 30,
                FlatStyle = FlatStyle.Flat,
                Location = new Point(Width - 116, 24),
                Anchor = AnchorStyles.Top | AnchorStyles.Right,
                Cursor = Cursors.Hand
            };
            _themeBtn.FlatAppearance.BorderSize = 1;
            _themeBtn.Click += (s, e) => { _dark = !_dark; ApplyTheme(); };

            _headerPanel.Controls.Add(accentStrip);
            _headerPanel.Controls.Add(_titleLabel);
            _headerPanel.Controls.Add(_subLabel);
            _headerPanel.Controls.Add(_themeBtn);

            // Body
            _bodyPanel = new Panel { Dock = DockStyle.Fill, Padding = new Padding(18, 12, 18, 14) };

            Panel statusBar = new Panel { Dock = DockStyle.Top, Height = 34 };
            _statusLocal = new Label { Location = new Point(2, 6), AutoSize = true, Font = new Font("Segoe UI", 9f, FontStyle.Bold) };
            _statusRemote = new Label { Location = new Point(360, 6), AutoSize = true, Font = new Font("Segoe UI", 9f, FontStyle.Regular) };
            statusBar.Controls.Add(_statusLocal);
            statusBar.Controls.Add(_statusRemote);

            TableLayoutPanel grid = new TableLayoutPanel
            {
                Dock = DockStyle.Top,
                Height = 258,
                ColumnCount = 3,
                RowCount = 1,
                Margin = new Padding(0, 8, 0, 12)
            };
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 34f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 34f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 32f));

            _groupOs = MakeGroupPanel("OS & SETUP");
            _groupCard = MakeGroupPanel("CARD & GAMES");
            _groupTools = MakeGroupPanel("TOOLS & DOCS");

            var bUpdate = MakeActionBtn("Update OS (Keep Data)", "OS-only upgrade via update.ps1", Color.FromArgb(10, 185, 230), true,
                () => RunScriptAsync("update.ps1", true, true));
            var bInstall = MakeActionBtn("Install / Reinstall OS", "Full install on existing card", Color.Transparent, false,
                () => RunScriptAsync("install.ps1", true, true));
            var bNewCard = MakeActionBtn("New Blank SD Card", "First-time setup for empty card", Color.Transparent, false,
                () => RunScriptAsync("new-card.ps1", true, true));
            var bUninstall = MakeActionBtn("Restore Stock OS", "Revert card to original system", Color.FromArgb(230, 0, 18), false,
                () => RunScriptAsync("uninstall.ps1", true, true));

            AddStack(_groupOs, bUpdate, bInstall, bNewCard, bUninstall);

            var bOpen = MakeActionBtn("Open Card (Mount)", "Unlock card in File Explorer", Color.FromArgb(16, 185, 129), true,
                () => RunScriptAsync("open-card.ps1", true, true));
            var bClose = MakeActionBtn("Close Card + Covers", "Fetch box art & lock safely", Color.Transparent, false,
                () => RunScriptAsync("close-card.ps1", true, true));
            var bSync = MakeActionBtn("Sync Covers (USB/SD)", "Download 200x200 box art", Color.Transparent, false,
                () => RunScriptAsync("sync-covers-usb.ps1", false, true));
            var bAdd = MakeActionBtn("Add Games", "Copy ROMs from games\\ folder", Color.Transparent, false,
                () => RunScriptAsync("add-games.ps1", true, true));

            AddStack(_groupCard, bOpen, bClose, bSync, bAdd);

            var bFix = MakeActionBtn("Fix Card", "Repair scrambled boot sector", Color.Transparent, false,
                () => RunScriptAsync("fix-card.ps1", true, true));
            var bLogs = MakeActionBtn("Collect Logs", "Export boot/debug logs", Color.Transparent, false,
                () => RunScriptAsync("collect-logs.ps1", true, true));
            var bPdf = MakeActionBtn("Two-Page Manual", "Open Arcadia-OS-Guide.pdf", Color.Transparent, false,
                OpenManual);
            var bRel = MakeActionBtn("GitHub Releases", "Open releases & downloads", Color.Transparent, false,
                () => OpenUrl(ReleasesUrl));

            AddStack(_groupTools, bFix, bLogs, bPdf, bRel);

            _actionBtns = new[] { bUpdate, bInstall, bNewCard, bUninstall, bOpen, bClose, bSync, bAdd, bFix, bLogs, bPdf, bRel };

            grid.Controls.Add(_groupOs, 0, 0);
            grid.Controls.Add(_groupCard, 1, 0);
            grid.Controls.Add(_groupTools, 2, 0);

            Label logLabel = new Label
            {
                Text = "ACTIVITY LOG",
                Dock = DockStyle.Top,
                Height = 22,
                Font = new Font("Segoe UI", 8f, FontStyle.Bold),
                Padding = new Padding(2, 4, 0, 0)
            };

            _logBox = new RichTextBox
            {
                Dock = DockStyle.Fill,
                ReadOnly = true,
                BorderStyle = BorderStyle.FixedSingle,
                Font = new Font("Consolas", 8.8f, FontStyle.Regular)
            };

            _bodyPanel.Controls.Add(_logBox);
            _bodyPanel.Controls.Add(logLabel);
            _bodyPanel.Controls.Add(grid);
            _bodyPanel.Controls.Add(statusBar);

            Controls.Add(_bodyPanel);
            Controls.Add(_headerPanel);

            Log("Arcadia OS Manager ready.");
            Log("Directory: " + _exeDir);
        }

        private Panel MakeGroupPanel(string title)
        {
            Panel p = new Panel { Dock = DockStyle.Fill, Margin = new Padding(4, 0, 4, 0), Padding = new Padding(10, 8, 10, 8) };
            Label lbl = new Label
            {
                Text = title,
                Dock = DockStyle.Top,
                Height = 22,
                Font = new Font("Segoe UI", 8f, FontStyle.Bold)
            };
            p.Controls.Add(lbl);
            return p;
        }

        private Button MakeActionBtn(string title, string tag, Color accent, bool solid, Action onClick)
        {
            Button b = new Button
            {
                Text = title,
                Tag = new object[] { accent, solid, tag },
                Height = 46,
                Dock = DockStyle.Top,
                FlatStyle = FlatStyle.Flat,
                TextAlign = ContentAlignment.MiddleLeft,
                Padding = new Padding(10, 0, 6, 0),
                Font = new Font("Segoe UI", 9.5f, FontStyle.Bold),
                Cursor = Cursors.Hand,
                Margin = new Padding(0, 4, 0, 4)
            };
            ToolTip tip = new ToolTip();
            tip.SetToolTip(b, tag);
            b.FlatAppearance.BorderSize = 1;
            b.Click += (s, e) => onClick();
            return b;
        }

        private void AddStack(Panel group, params Button[] buttons)
        {
            for (int i = buttons.Length - 1; i >= 0; i--)
            {
                Panel spacer = new Panel { Dock = DockStyle.Top, Height = 7 };
                group.Controls.Add(buttons[i]);
                group.Controls.Add(spacer);
            }
        }

        private void ApplyTheme()
        {
            Color bg = _dark ? Color.FromArgb(13, 17, 23) : Color.FromArgb(246, 248, 250);
            Color hdr = _dark ? Color.FromArgb(20, 24, 31) : Color.FromArgb(255, 255, 255);
            Color card = _dark ? Color.FromArgb(22, 27, 34) : Color.FromArgb(255, 255, 255);
            Color text = _dark ? Color.FromArgb(240, 246, 252) : Color.FromArgb(20, 24, 31);
            Color muted = _dark ? Color.FromArgb(154, 165, 180) : Color.FromArgb(82, 95, 112);
            Color border = _dark ? Color.FromArgb(48, 54, 61) : Color.FromArgb(213, 220, 228);
            Color btnBg = _dark ? Color.FromArgb(31, 38, 48) : Color.FromArgb(242, 245, 248);

            BackColor = bg;
            _bodyPanel.BackColor = bg;
            _headerPanel.BackColor = hdr;
            _titleLabel.ForeColor = text;
            _subLabel.ForeColor = muted;
            _themeBtn.Text = _dark ? "Light" : "Dark";
            _themeBtn.BackColor = btnBg;
            _themeBtn.ForeColor = text;
            _themeBtn.FlatAppearance.BorderColor = border;

            foreach (Panel grp in new[] { _groupOs, _groupCard, _groupTools })
            {
                grp.BackColor = card;
                foreach (Control c in grp.Controls)
                {
                    if (c is Label) c.ForeColor = muted;
                }
            }

            foreach (Button b in _actionBtns)
            {
                object[] meta = (object[])b.Tag;
                Color accent = (Color)meta[0];
                bool solid = (bool)meta[1];
                if (solid && accent != Color.Transparent)
                {
                    b.BackColor = accent;
                    b.ForeColor = Color.FromArgb(8, 18, 26);
                    b.FlatAppearance.BorderColor = accent;
                }
                else
                {
                    b.BackColor = btnBg;
                    b.ForeColor = (accent == Color.FromArgb(230, 0, 18)) ? Color.FromArgb(240, 72, 72) : text;
                    b.FlatAppearance.BorderColor = border;
                }
            }

            _logBox.BackColor = _dark ? Color.FromArgb(10, 13, 18) : Color.FromArgb(255, 255, 255);
            _logBox.ForeColor = _dark ? Color.FromArgb(210, 220, 232) : Color.FromArgb(24, 28, 36);
            CheckEnvironment();
        }

        private void CheckEnvironment()
        {
            string localRoot = Path.Combine(_exeDir, "card", "nzeus", "nzroot.img");
            if (File.Exists(localRoot))
            {
                _statusLocal.Text = "Local OS image: FOUND (card\\nzeus\\nzroot.img)";
                _statusLocal.ForeColor = _dark ? Color.FromArgb(52, 211, 153) : Color.FromArgb(16, 145, 98);
            }
            else
            {
                _statusLocal.Text = "Mode: Portable (fetches scripts & updates from GitHub)";
                _statusLocal.ForeColor = _dark ? Color.FromArgb(124, 227, 252) : Color.FromArgb(7, 89, 110);
            }
            if (string.IsNullOrEmpty(_statusRemote.Text))
                _statusRemote.Text = "Latest release: checking...";
            _statusRemote.ForeColor = _dark ? Color.FromArgb(154, 165, 180) : Color.FromArgb(82, 95, 112);
        }

        private void FetchLatestReleaseAsync()
        {
            Task.Run(() =>
            {
                try
                {
                    HttpWebRequest req = (HttpWebRequest)WebRequest.Create(ApiReleaseUrl);
                    req.UserAgent = "Arcadia-OS-Manager";
                    req.Timeout = 8000;
                    using (HttpWebResponse resp = (HttpWebResponse)req.GetResponse())
                    using (StreamReader sr = new StreamReader(resp.GetResponseStream()))
                    {
                        string json = sr.ReadToEnd();
                        Match m = Regex.Match(json, "\"tag_name\"\\s*:\\s*\"([^\"]+)\"");
                        string tag = m.Success ? m.Groups[1].Value : "available";
                        bool hasImg = json.Contains("\"nzroot.img\"");
                        Invoke((Action)(() =>
                        {
                            _statusRemote.Text = "GitHub release: " + tag + (hasImg ? " (nzroot.img ready)" : " (no nzroot.img asset yet)");
                            Log("Latest GitHub release: " + tag + (hasImg ? " — nzroot.img available for auto-update." : " — upload nzroot.img to enable auto-download."));
                        }));
                    }
                }
                catch
                {
                    Invoke((Action)(() =>
                    {
                        _statusRemote.Text = "GitHub release: offline / not published yet";
                    }));
                }
            });
        }

        private string ResolveScriptDir(string scriptName)
        {
            string c1 = Path.Combine(_exeDir, "more", "installer");
            if (File.Exists(Path.Combine(c1, scriptName)) && File.Exists(Path.Combine(c1, "NzeusCard.psm1")))
                return c1;

            string c2 = Path.Combine(_exeDir, "installer");
            if (File.Exists(Path.Combine(c2, scriptName)) && File.Exists(Path.Combine(c2, "NzeusCard.psm1")))
                return c2;

            string tempDir = Path.Combine(Path.GetTempPath(), "arcadia-manager-scripts");
            Directory.CreateDirectory(tempDir);
            using (WebClient wc = new WebClient())
            {
                wc.Headers.Add("User-Agent", "Arcadia-OS-Manager");
                Log("Downloading helper module NzeusCard.psm1...");
                wc.DownloadFile(RawInstallerBase + "NzeusCard.psm1", Path.Combine(tempDir, "NzeusCard.psm1"));
                Log("Downloading " + scriptName + "...");
                wc.DownloadFile(RawInstallerBase + scriptName, Path.Combine(tempDir, scriptName));
                if (scriptName == "close-card.ps1")
                {
                    Log("Downloading fetch-covers.ps1...");
                    wc.DownloadFile(RawInstallerBase + "fetch-covers.ps1", Path.Combine(tempDir, "fetch-covers.ps1"));
                }
                if (scriptName == "new-card.ps1")
                {
                    try { wc.DownloadFile(RawInstallerBase + "rescue-board.scr", Path.Combine(tempDir, "rescue-board.scr")); } catch { }
                }
            }
            return tempDir;
        }

        private void RunScriptAsync(string scriptName, bool elevate, bool interactiveWindow)
        {
            Task.Run(() =>
            {
                try
                {
                    string scriptDir = ResolveScriptDir(scriptName);
                    string scriptPath = Path.Combine(scriptDir, scriptName);
                    Log("Launching " + scriptName + (elevate ? " (Admin prompt)..." : "..."));

                    ProcessStartInfo psi = new ProcessStartInfo
                    {
                        FileName = "powershell.exe",
                        Arguments = "-NoProfile -ExecutionPolicy Bypass -File \"" + scriptPath + "\"",
                        WorkingDirectory = _exeDir,
                        UseShellExecute = interactiveWindow || elevate
                    };
                    if (elevate) psi.Verb = "runas";

                    if (!interactiveWindow && !elevate)
                    {
                        psi.RedirectStandardOutput = true;
                        psi.RedirectStandardError = true;
                        psi.CreateNoWindow = true;
                    }

                    Process p = Process.Start(psi);
                    if (!interactiveWindow && !elevate && p != null)
                    {
                        string output = p.StandardOutput.ReadToEnd();
                        string err = p.StandardError.ReadToEnd();
                        p.WaitForExit();
                        if (!string.IsNullOrWhiteSpace(output)) Log(output.Trim());
                        if (!string.IsNullOrWhiteSpace(err)) Log("ERR: " + err.Trim());
                    }
                    else
                    {
                        Log("Opened " + scriptName + " window.");
                    }
                }
                catch (System.ComponentModel.Win32Exception)
                {
                    Log("Cancelled or administrator permission declined.");
                }
                catch (Exception ex)
                {
                    Log("Error: " + ex.Message);
                }
            });
        }

        private void OpenManual()
        {
            string localPdf = Path.Combine(_exeDir, "Arcadia-OS-Guide.pdf");
            if (File.Exists(localPdf))
            {
                Log("Opening local manual: " + localPdf);
                Process.Start(new ProcessStartInfo(localPdf) { UseShellExecute = true });
            }
            else
            {
                OpenUrl(RepoUrl + "/blob/main/Arcadia-OS-Guide.pdf");
            }
        }

        private void OpenUrl(string url)
        {
            Log("Opening " + url);
            Process.Start(new ProcessStartInfo(url) { UseShellExecute = true });
        }

        private void Log(string line)
        {
            if (InvokeRequired)
            {
                Invoke((Action)(() => Log(line)));
                return;
            }
            _logBox.AppendText("[" + DateTime.Now.ToString("HH:mm:ss") + "] " + line + Environment.NewLine);
            _logBox.ScrollToCaret();
        }
    }

    static class Program
    {
        [STAThread]
        static void Main()
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm());
        }
    }
}
