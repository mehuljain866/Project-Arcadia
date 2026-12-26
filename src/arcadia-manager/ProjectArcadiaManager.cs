using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Net;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ProjectArcadiaManager
{
    public class NeoTheme
    {
        public bool Dark;
        public Color Bg;
        public Color Card;
        public Color Border;
        public Color Shadow;
        public Color Text;
        public Color Muted;
        public Color HeaderBg;
        public Color LogBg;
        public Color Yellow;
        public Color Coral;
        public Color Mint;
        public Color Violet;
        public Color Lime;
        public Color Sky;
        public Color NeutralBtn;

        public static NeoTheme Light()
        {
            return new NeoTheme
            {
                Dark = false,
                Bg = Color.FromArgb(255, 251, 240),        // Warm cream
                Card = Color.FromArgb(255, 255, 255),
                Border = Color.FromArgb(17, 17, 17),
                Shadow = Color.FromArgb(17, 17, 17),
                Text = Color.FromArgb(17, 17, 17),
                Muted = Color.FromArgb(72, 72, 78),
                HeaderBg = Color.FromArgb(255, 224, 71),   // Bold sunshine yellow
                LogBg = Color.FromArgb(255, 255, 255),
                Yellow = Color.FromArgb(255, 224, 71),
                Coral = Color.FromArgb(255, 107, 107),
                Mint = Color.FromArgb(78, 205, 196),
                Violet = Color.FromArgb(167, 139, 250),
                Lime = Color.FromArgb(163, 230, 53),
                Sky = Color.FromArgb(56, 189, 248),
                NeutralBtn = Color.FromArgb(255, 251, 240)
            };
        }

        public static NeoTheme DarkMode()
        {
            return new NeoTheme
            {
                Dark = true,
                Bg = Color.FromArgb(20, 20, 24),           // Rich brutal charcoal
                Card = Color.FromArgb(32, 32, 40),
                Border = Color.FromArgb(245, 242, 235),    // Crisp chalk outline
                Shadow = Color.FromArgb(0, 0, 0),          // Hard black offset shadow
                Text = Color.FromArgb(245, 242, 235),
                Muted = Color.FromArgb(175, 173, 168),
                HeaderBg = Color.FromArgb(36, 36, 46),
                LogBg = Color.FromArgb(16, 16, 20),
                Yellow = Color.FromArgb(255, 224, 71),
                Coral = Color.FromArgb(255, 107, 107),
                Mint = Color.FromArgb(78, 205, 196),
                Violet = Color.FromArgb(167, 139, 250),
                Lime = Color.FromArgb(163, 230, 53),
                Sky = Color.FromArgb(56, 189, 248),
                NeutralBtn = Color.FromArgb(44, 44, 56)
            };
        }
    }

    public class NeoButton : Control
    {
        public Color FillColor = Color.White;
        public Color InkColor = Color.Black;
        public Color BorderColor = Color.Black;
        public Color ShadowColor = Color.Black;
        public string Subtitle = "";
        public int ShadowOffset = 4;
        private bool _hover;
        private bool _down;

        public NeoButton()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer |
                     ControlStyles.ResizeRedraw | ControlStyles.UserPaint, true);
            Cursor = Cursors.Hand;
            Font = new Font("Segoe UI", 9.5f, FontStyle.Bold);
        }

        protected override void OnMouseEnter(EventArgs e) { _hover = true; Invalidate(); base.OnMouseEnter(e); }
        protected override void OnMouseLeave(EventArgs e) { _hover = false; _down = false; Invalidate(); base.OnMouseLeave(e); }
        protected override void OnMouseDown(MouseEventArgs e) { if (e.Button == MouseButtons.Left) { _down = true; Invalidate(); } base.OnMouseDown(e); }
        protected override void OnMouseUp(MouseEventArgs e) { _down = false; Invalidate(); base.OnMouseUp(e); }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.Clear(Parent != null ? Parent.BackColor : Color.White);

            int ox = _down ? ShadowOffset - 1 : (_hover ? 1 : 0);
            int oy = _down ? ShadowOffset - 1 : (_hover ? 1 : 0);
            Rectangle shadowRect = new Rectangle(ShadowOffset, ShadowOffset, Width - ShadowOffset - 2, Height - ShadowOffset - 2);
            Rectangle bodyRect = new Rectangle(ox, oy, Width - ShadowOffset - 2, Height - ShadowOffset - 2);

            using (GraphicsPath sp = RoundedPath(shadowRect, 8))
            using (Brush sb = new SolidBrush(ShadowColor))
                g.FillPath(sb, sp);

            using (GraphicsPath bp = RoundedPath(bodyRect, 8))
            using (Brush bb = new SolidBrush(FillColor))
            using (Pen pen = new Pen(BorderColor, 2.2f))
            {
                g.FillPath(bb, bp);
                g.DrawPath(pen, bp);
            }

            if (string.IsNullOrEmpty(Subtitle))
            {
                TextRenderer.DrawText(g, Text, Font, bodyRect, InkColor,
                    TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
            }
            else
            {
                Rectangle topR = new Rectangle(bodyRect.X + 12, bodyRect.Y + 6, bodyRect.Width - 20, 20);
                Rectangle botR = new Rectangle(bodyRect.X + 12, bodyRect.Y + 25, bodyRect.Width - 20, 16);
                TextRenderer.DrawText(g, Text, Font, topR, InkColor, TextFormatFlags.Left | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
                using (Font subF = new Font("Segoe UI", 7.8f, FontStyle.Regular))
                {
                    Color sc = Color.FromArgb(200, InkColor);
                    TextRenderer.DrawText(g, Subtitle, subF, botR, sc, TextFormatFlags.Left | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
                }
            }
        }

        public static GraphicsPath RoundedPath(Rectangle r, int rad)
        {
            GraphicsPath path = new GraphicsPath();
            int d = rad * 2;
            path.AddArc(r.X, r.Y, d, d, 180, 90);
            path.AddArc(r.Right - d, r.Y, d, d, 270, 90);
            path.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
            path.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
            path.CloseFigure();
            return path;
        }
    }

    public class NeoCard : Panel
    {
        public Color CardFill = Color.White;
        public Color BorderColor = Color.Black;
        public Color ShadowColor = Color.Black;
        public Color TabColor = Color.FromArgb(255, 224, 71);
        public string HeaderText = "";
        public Color HeaderInk = Color.Black;

        public NeoCard()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer |
                     ControlStyles.ResizeRedraw | ControlStyles.UserPaint, true);
            Padding = new Padding(12, 36, 16, 14);
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.Clear(Parent != null ? Parent.BackColor : Color.White);

            Rectangle sr = new Rectangle(5, 5, Width - 7, Height - 7);
            Rectangle br = new Rectangle(1, 1, Width - 7, Height - 7);
            Rectangle hdr = new Rectangle(1, 1, Width - 7, 29);

            using (GraphicsPath sp = NeoButton.RoundedPath(sr, 9))
            using (Brush sb = new SolidBrush(ShadowColor))
                g.FillPath(sb, sp);

            using (GraphicsPath bp = NeoButton.RoundedPath(br, 9))
            using (Brush bb = new SolidBrush(CardFill))
            {
                g.FillPath(bb, bp);
                g.SetClip(bp);
                using (Brush tb = new SolidBrush(TabColor))
                    g.FillRectangle(tb, hdr);
                g.ResetClip();
                using (Pen pen = new Pen(BorderColor, 2.4f))
                {
                    g.DrawPath(pen, bp);
                    g.DrawLine(pen, br.Left, br.Top + 29, br.Right, br.Top + 29);
                }
            }

            if (!string.IsNullOrEmpty(HeaderText))
            {
                using (Font hf = new Font("Segoe UI", 8.5f, FontStyle.Bold))
                {
                    TextRenderer.DrawText(g, HeaderText, hf, new Rectangle(12, 2, Width - 28, 28),
                        HeaderInk, TextFormatFlags.Left | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix);
                }
            }
        }
    }

    public class MainForm : Form
    {
        private const string RepoOwner = "mehuljain866";
        private const string RepoName = "Project-Arcadia";
        private const string RepoUrl = "https://github.com/" + RepoOwner + "/" + RepoName;
        private const string ReleasesUrl = RepoUrl + "/releases/latest";
        private const string ApiReleaseUrl = "https://api.github.com/repos/" + RepoOwner + "/" + RepoName + "/releases/latest";
        private const string RawInstallerBase = "https://raw.githubusercontent.com/" + RepoOwner + "/" + RepoName + "/main/more/installer/";

        private readonly string _exeDir;
        private NeoTheme _th = NeoTheme.Light();
        private int _activeTab = 0;

        private Panel _headerPanel;
        private Label _titleLabel;
        private Label _subLabel;
        private NeoButton _btnTheme;
        private NeoButton[] _tabBtns;

        private Panel _statusStrip;
        private Label _statusLocal;
        private Label _statusRemote;

        private Panel _pageActions;
        private Panel _pageGuide;
        private Panel _pageAbout;

        private NeoCard _cardOs, _cardGame, _cardTool, _cardLog;
        private NeoCard _cardGuideSteps, _cardGuideKeys, _cardGuideSystems, _cardAboutInfo;
        private NeoButton[] _actionBtns;
        private NeoButton[] _accentBtns;
        private RichTextBox _logBox, _guideKeysBox, _guideStepsBox, _guideSysBox, _aboutBox;

        public MainForm()
        {
            _exeDir = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\', '/');
            ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;

            Text = "Project Arcadia Manager";
            Size = new Size(920, 680);
            MinimumSize = new Size(840, 620);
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
                using (Brush s = new SolidBrush(Color.FromArgb(17, 17, 17)))
                    g.FillRectangle(s, 7, 4, 21, 26);
                using (Brush b = new SolidBrush(Color.FromArgb(255, 224, 71)))
                    g.FillRectangle(b, 5, 2, 21, 26);
                using (Pen p = new Pen(Color.FromArgb(17, 17, 17), 2.2f))
                    g.DrawRectangle(p, 5, 2, 21, 26);
                using (Brush sb = new SolidBrush(Color.FromArgb(78, 205, 196)))
                    g.FillRectangle(sb, 8, 5, 15, 10);
                using (Pen sp = new Pen(Color.FromArgb(17, 17, 17), 1.5f))
                    g.DrawRectangle(sp, 8, 5, 15, 10);
                using (Brush rb = new SolidBrush(Color.FromArgb(255, 107, 107)))
                    g.FillEllipse(rb, 18, 19, 5, 5);
                using (Brush gb = new SolidBrush(Color.FromArgb(17, 17, 17)))
                    g.FillRectangle(gb, 8, 20, 6, 2);
            }
            return Icon.FromHandle(bmp.GetHicon());
        }

        private void BuildUi()
        {
            // Header banner
            _headerPanel = new Panel { Dock = DockStyle.Top, Height = 88 };
            _headerPanel.Paint += (s, e) =>
            {
                using (Pen p = new Pen(_th.Border, 3f))
                    e.Graphics.DrawLine(p, 0, _headerPanel.Height - 2, _headerPanel.Width, _headerPanel.Height - 2);
            };

            _titleLabel = new Label
            {
                Text = "PROJECT ARCADIA MANAGER",
                Font = new Font("Segoe UI", 17.5f, FontStyle.Bold),
                Location = new Point(22, 14),
                AutoSize = true
            };
            _subLabel = new Label
            {
                Text = "All-in-one portable R36S V2.7 installer, safe updater, card manager, covers & full manual",
                Font = new Font("Segoe UI", 9.2f, FontStyle.Bold),
                Location = new Point(24, 50),
                AutoSize = true
            };

            _btnTheme = new NeoButton { Text = "DARK MODE", Size = new Size(124, 42), Dock = DockStyle.Fill };
            _btnTheme.Click += (s, e) => { _th = _th.Dark ? NeoTheme.Light() : NeoTheme.DarkMode(); ApplyTheme(); };

            Panel themeWrap = new Panel { Dock = DockStyle.Right, Width = 152, Padding = new Padding(8, 22, 20, 22), BackColor = Color.Transparent };
            themeWrap.Controls.Add(_btnTheme);

            _headerPanel.Controls.Add(_titleLabel);
            _headerPanel.Controls.Add(_subLabel);
            _headerPanel.Controls.Add(themeWrap);

            // Top tab navigation + status strip
            _statusStrip = new Panel { Dock = DockStyle.Top, Height = 56, Padding = new Padding(18, 8, 18, 4) };
            NeoButton t0 = new NeoButton { Text = "ACTIONS", Size = new Size(124, 38), Location = new Point(18, 10) };
            NeoButton t1 = new NeoButton { Text = "GUIDE & KEYS", Size = new Size(140, 38), Location = new Point(150, 10) };
            NeoButton t2 = new NeoButton { Text = "ABOUT", Size = new Size(110, 38), Location = new Point(298, 10) };
            t0.Click += (s, e) => SwitchTab(0);
            t1.Click += (s, e) => SwitchTab(1);
            t2.Click += (s, e) => SwitchTab(2);
            _tabBtns = new[] { t0, t1, t2 };

            _statusLocal = new Label { Location = new Point(428, 12), AutoSize = true, Font = new Font("Segoe UI", 8.6f, FontStyle.Bold) };
            _statusRemote = new Label { Location = new Point(428, 30), AutoSize = true, Font = new Font("Segoe UI", 8.3f, FontStyle.Regular) };

            _statusStrip.Controls.AddRange(new Control[] { t0, t1, t2, _statusLocal, _statusRemote });

            // Pages container
            Panel host = new Panel { Dock = DockStyle.Fill, Padding = new Padding(16, 4, 16, 14) };
            _pageActions = BuildActionsPage();
            _pageGuide = BuildGuidePage();
            _pageAbout = BuildAboutPage();
            host.Controls.Add(_pageActions);
            host.Controls.Add(_pageGuide);
            host.Controls.Add(_pageAbout);

            Controls.Add(host);
            Controls.Add(_statusStrip);
            Controls.Add(_headerPanel);

            SwitchTab(0);
            Log("Project Arcadia Manager ready.");
            Log("Working folder: " + _exeDir);
        }

        private Panel BuildActionsPage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };
            TableLayoutPanel grid = new TableLayoutPanel
            {
                Dock = DockStyle.Top,
                Height = 296,
                ColumnCount = 3,
                RowCount = 1,
                Margin = new Padding(0, 0, 0, 10)
            };
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 33.3f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 33.3f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 33.4f));

            _cardOs = new NeoCard { Dock = DockStyle.Fill, HeaderText = "01  OS & SETUP", Margin = new Padding(2, 0, 6, 8) };
            _cardGame = new NeoCard { Dock = DockStyle.Fill, HeaderText = "02  CARD & GAMES", Margin = new Padding(4, 0, 4, 8) };
            _cardTool = new NeoCard { Dock = DockStyle.Fill, HeaderText = "03  TOOLS & DOCS", Margin = new Padding(6, 0, 2, 8) };

            var bUpdate = MakeBtn("Update OS (Keep Data)", "OS-only upgrade from GitHub Releases", () => RunScriptAsync("update.ps1", true, true));
            var bInstall = MakeBtn("Install / Reinstall OS", "Full install on existing R36S card", () => RunScriptAsync("install.ps1", true, true));
            var bNewCard = MakeBtn("New Blank SD Card", "Set up an empty microSD card", () => RunScriptAsync("new-card.ps1", true, true));
            var bRestore = MakeBtn("Restore Stock OS", "Revert card back to original system", () => RunScriptAsync("uninstall.ps1", true, true));
            AddButtons(_cardOs, bUpdate, bInstall, bNewCard, bRestore);

            var bOpen = MakeBtn("Open Card (Mount)", "Unlock & open SD in File Explorer", () => RunScriptAsync("open-card.ps1", true, true));
            var bClose = MakeBtn("Close Card + Covers", "Fetch box art & lock safely", () => RunScriptAsync("close-card.ps1", true, true));
            var bSync = MakeBtn("Sync Covers (USB/SD)", "Download 200x200 box art via MTP/SD", () => RunScriptAsync("sync-covers-usb.ps1", false, true));
            var bAdd = MakeBtn("Add Games", "Copy ROMs from local games\\ folder", () => RunScriptAsync("add-games.ps1", true, true));
            AddButtons(_cardGame, bOpen, bClose, bSync, bAdd);

            var bFix = MakeBtn("Fix Card", "Repair scrambled R36S boot sector", () => RunScriptAsync("fix-card.ps1", true, true));
            var bLogs = MakeBtn("Collect Logs", "Export boot/debug logs from card", () => RunScriptAsync("collect-logs.ps1", true, true));
            var bPdf = MakeBtn("Two-Page PDF Manual", "Open Arcadia-OS-Guide.pdf", OpenManual);
            var bRel = MakeBtn("GitHub Releases", "Open repo & image downloads", () => OpenUrl(ReleasesUrl));
            AddButtons(_cardTool, bFix, bLogs, bPdf, bRel);

            _actionBtns = new[] { bUpdate, bInstall, bNewCard, bRestore, bOpen, bClose, bSync, bAdd, bFix, bLogs, bPdf, bRel };
            _accentBtns = new[] { bUpdate, bOpen, bRestore, bPdf };

            grid.Controls.Add(_cardOs, 0, 0);
            grid.Controls.Add(_cardGame, 1, 0);
            grid.Controls.Add(_cardTool, 2, 0);

            _cardLog = new NeoCard { Dock = DockStyle.Fill, HeaderText = "ACTIVITY LOG", Margin = new Padding(2, 6, 2, 0) };
            _logBox = new RichTextBox
            {
                Dock = DockStyle.Fill,
                ReadOnly = true,
                BorderStyle = BorderStyle.None,
                Font = new Font("Consolas", 8.8f, FontStyle.Regular)
            };
            _cardLog.Controls.Add(_logBox);

            p.Controls.Add(_cardLog);
            p.Controls.Add(grid);
            return p;
        }

        private Panel BuildGuidePage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };
            TableLayoutPanel grid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, RowCount = 2 };
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            grid.RowStyles.Add(new RowStyle(SizeType.Percent, 54f));
            grid.RowStyles.Add(new RowStyle(SizeType.Percent, 46f));

            _cardGuideSteps = new NeoCard { Dock = DockStyle.Fill, HeaderText = "INSTALL, UPDATE & ADD GAMES", Margin = new Padding(2, 0, 6, 8) };
            _guideStepsBox = MakeInfoBox(
                "FIRST-TIME / REINSTALL:\r\n" +
                "1. Download nzroot.img & nzdata.img from GitHub Releases\r\n" +
                "   into card\\nzeus\\ beside this app.\r\n" +
                "2. Existing R36S card: click [Install / Reinstall OS].\r\n" +
                "   Blank microSD card: click [New Blank SD Card].\r\n\r\n" +
                "SAFE UPDATE (NO DATA LOST):\r\n" +
                "- Click [Update OS (Keep Data)]. Downloads only nzroot.img\r\n" +
                "  and verifies SHA-256 before replacing.\r\n" +
                "- KEEPS: ROMs, covers, saves, save states, videos, photos!\r\n\r\n" +
                "ADDING GAMES & BOX ART:\r\n" +
                "- Option A (SD reader): [Open Card] -> copy ROMs to\r\n" +
                "  D:\\nzeus\\games\\roms\\<sys>\\ -> [Close Card + Covers].\r\n" +
                "- Option B (USB cable): Plug bottom OTG port while ON ->\r\n" +
                "  drag to This PC\\Arcadia OS\\Games\\roms\\<sys>\\ ->\r\n" +
                "  click [Sync Covers (USB/SD)]."
            );
            _cardGuideSteps.Controls.Add(_guideStepsBox);

            _cardGuideKeys = new NeoCard { Dock = DockStyle.Fill, HeaderText = "CONSOLE LAYOUT & SHORTCUTS", Margin = new Padding(6, 0, 2, 8) };
            _guideKeysBox = MakeInfoBox(
                "HARDWARE (VERTICAL R36S V2.7):\r\n" +
                "- Top shoulders: L1 (outer), L2 (inner), R2 (inner), R1 (outer)\r\n" +
                "- Left side: Power button\r\n" +
                "- Right side: Vol +/- and OS MicroSD slot BELOW Volume\r\n" +
                "- Center: black FN button | Bottom: USB-C OTG port\r\n\r\n" +
                "SHORTCUTS:\r\n" +
                "- D-Pad / Stick      Browse (hold to auto-repeat)\r\n" +
                "- A / Hold A / START Launch / Software Options\r\n" +
                "- L1 / R1            Cycle consoles + Favorites\r\n" +
                "- L1 + R1            Jump directly to Favorites\r\n" +
                "- SELECT + L1        PNG screenshot -> pictures\\Screenshots\\\r\n" +
                "- SELECT + START     Save & exit game to HOME\r\n" +
                "- Vol +/- (hold)     Volume +-10% | 2x Vol- = Mute\r\n" +
                "- FN + Vol +/-       Brightness +-10% (hold to repeat)\r\n" +
                "- Power tap / Hold   s2idle sleep / red slide to power off\r\n" +
                "- Album/Media Hold X Multi-select (A toggle, X del, B cancel)"
            );
            _cardGuideKeys.Controls.Add(_guideKeysBox);

            _cardGuideSystems = new NeoCard { Dock = DockStyle.Fill, HeaderText = "SUPPORTED SYSTEMS & EXTENSIONS", Margin = new Padding(2, 4, 2, 0) };
            _guideSysBox = MakeInfoBox(
                "ROM folder root: <SD>\\nzeus\\games\\roms\\   |   Covers: <SD>\\nzeus\\games\\covers\\\r\n\r\n" +
                "  GBA          gba\\          .gba                       gpSP (libretro, -m int)\r\n" +
                "  GBC          gbc\\          .gbc, .gb                  Gambatte (libretro)\r\n" +
                "  GB           gb\\           .gb                        Gambatte (libretro)\r\n" +
                "  NES          nes\\          .nes                       FCEUmm (libretro)\r\n" +
                "  SNES         snes\\         .sfc, .smc                 Snes9x 2005\r\n" +
                "  Mega Drive   megadrive\\    .md, .bin, .gen            Genesis Plus GX\r\n" +
                "  PlayStation  psx\\          .cue (+ .bin), .chd, .pbp  nzeus-pcsx\r\n\r\n" +
                "NOTE: For PS1, a bare .bin will NOT appear. Copy the matching .cue file alongside\r\n" +
                "its .bin and make sure filename case matches inside the .cue."
            );
            _cardGuideSystems.Controls.Add(_guideSysBox);

            grid.Controls.Add(_cardGuideSteps, 0, 0);
            grid.Controls.Add(_cardGuideKeys, 1, 0);
            grid.Controls.Add(_cardGuideSystems, 0, 1);
            grid.SetColumnSpan(_cardGuideSystems, 2);
            p.Controls.Add(grid);
            return p;
        }

        private Panel BuildAboutPage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };
            _cardAboutInfo = new NeoCard { Dock = DockStyle.Fill, HeaderText = "PROJECT ARCADIA MANAGER  |  ABOUT & PORTABILITY" };
            _aboutBox = MakeInfoBox(
                "PROJECT ARCADIA  (Arcadia OS v1.67)\r\n" +
                "Custom Nintendo Switch-style frontend in pure C for the R36S V2.7 clone\r\n" +
                "(HiChip E3100 / single-core MIPS 74Kc @ 900 MHz / 128 MB RAM / 640x480 IPS).\r\n\r\n" +
                "PORTABILITY:\r\n" +
                "- This single EXE is completely portable (zero external runtimes required).\r\n" +
                "- If run outside the repository folder, it automatically downloads helper\r\n" +
                "  PowerShell scripts from GitHub into %TEMP%\\arcadia-manager-scripts\\.\r\n" +
                "- Works on Windows 10 and Windows 11 with USB card readers or built-in SD slots.\r\n\r\n" +
                "KEY HARDWARE NOTES:\r\n" +
                "- Only for the HiChip E3100 R36S V2.7 clone (NOT RK3326 units).\r\n" +
                "- No hardware RTC/CMOS battery on this board (clock hidden by default).\r\n" +
                "- Video player skips CPU scaling for <=640x480 clips and uses hardframedrop.\r\n" +
                "- USB MTP runs with loop_on_disconnect=1 and sync_when_close=0 for stable transfers.\r\n\r\n" +
                "LINKS:\r\n" +
                "- Repository:  https://github.com/mehuljain866/Project-Arcadia\r\n" +
                "- Releases:    https://github.com/mehuljain866/Project-Arcadia/releases/latest\r\n\r\n" +
                "LICENSE & CREDIT:\r\n" +
                "Licensed under GNU GPLv3. Based on nzeuslab/nzeus-deck (installer/boot scripts,\r\n" +
                "emulator packaging, and Debian 12 / SiarheiVolkau/linux-hichip kernel base)."
            );
            _cardAboutInfo.Controls.Add(_aboutBox);
            p.Controls.Add(_cardAboutInfo);
            return p;
        }

        private RichTextBox MakeInfoBox(string content)
        {
            return new RichTextBox
            {
                Dock = DockStyle.Fill,
                ReadOnly = true,
                BorderStyle = BorderStyle.None,
                Font = new Font("Consolas", 8.8f, FontStyle.Regular),
                Text = content
            };
        }

        private NeoButton MakeBtn(string title, string sub, Action onClick)
        {
            NeoButton b = new NeoButton { Text = title, Subtitle = sub, Dock = DockStyle.Top, Height = 52 };
            b.Click += (s, e) => onClick();
            return b;
        }

        private void AddButtons(NeoCard card, params NeoButton[] buttons)
        {
            for (int i = buttons.Length - 1; i >= 0; i--)
            {
                card.Controls.Add(buttons[i]);
                card.Controls.Add(new Panel { Dock = DockStyle.Top, Height = 6 });
            }
        }

        private void SwitchTab(int idx)
        {
            _activeTab = idx;
            _pageActions.Visible = (idx == 0);
            _pageGuide.Visible = (idx == 1);
            _pageAbout.Visible = (idx == 2);
            StyleTabs();
        }

        private void StyleTabs()
        {
            Color[] activeCols = { _th.Yellow, _th.Mint, _th.Violet };
            for (int i = 0; i < _tabBtns.Length; i++)
            {
                bool active = (i == _activeTab);
                _tabBtns[i].FillColor = active ? activeCols[i] : _th.NeutralBtn;
                _tabBtns[i].InkColor = active ? Color.FromArgb(17, 17, 17) : _th.Text;
                _tabBtns[i].BorderColor = _th.Border;
                _tabBtns[i].ShadowColor = _th.Shadow;
                _tabBtns[i].Invalidate();
            }
        }

        private void ApplyTheme()
        {
            BackColor = _th.Bg;
            _headerPanel.BackColor = _th.HeaderBg;
            _statusStrip.BackColor = _th.Bg;
            _titleLabel.ForeColor = _th.Dark ? _th.Yellow : _th.Text;
            _subLabel.ForeColor = _th.Dark ? _th.Muted : Color.FromArgb(30, 30, 30);

            _btnTheme.Text = _th.Dark ? "LIGHT MODE" : "DARK MODE";
            _btnTheme.FillColor = _th.Dark ? _th.Yellow : Color.FromArgb(17, 17, 17);
            _btnTheme.InkColor = _th.Dark ? Color.FromArgb(17, 17, 17) : Color.FromArgb(255, 251, 240);
            _btnTheme.BorderColor = _th.Border;
            _btnTheme.ShadowColor = _th.Shadow;

            NeoCard[] cards = { _cardOs, _cardGame, _cardTool, _cardLog, _cardGuideSteps, _cardGuideKeys, _cardGuideSystems, _cardAboutInfo };
            Color[] tabCols = { _th.Coral, _th.Mint, _th.Violet, _th.Yellow, _th.Yellow, _th.Coral, _th.Lime, _th.Sky };
            for (int i = 0; i < cards.Length; i++)
            {
                cards[i].CardFill = _th.Card;
                cards[i].BorderColor = _th.Border;
                cards[i].ShadowColor = _th.Shadow;
                cards[i].TabColor = tabCols[i];
                cards[i].HeaderInk = Color.FromArgb(17, 17, 17);
                cards[i].Invalidate();
            }

            foreach (NeoButton b in _actionBtns)
            {
                b.FillColor = _th.NeutralBtn;
                b.InkColor = _th.Text;
                b.BorderColor = _th.Border;
                b.ShadowColor = _th.Shadow;
                b.Invalidate();
            }
            // Signature Neo-Brutalist color blocks on key primary actions
            _accentBtns[0].FillColor = _th.Sky;    _accentBtns[0].InkColor = Color.FromArgb(17, 17, 17); // Update OS
            _accentBtns[1].FillColor = _th.Mint;   _accentBtns[1].InkColor = Color.FromArgb(17, 17, 17); // Open Card
            _accentBtns[2].FillColor = _th.Coral;  _accentBtns[2].InkColor = Color.FromArgb(17, 17, 17); // Restore Stock
            _accentBtns[3].FillColor = _th.Yellow; _accentBtns[3].InkColor = Color.FromArgb(17, 17, 17); // PDF Manual

            foreach (RichTextBox r in new[] { _logBox, _guideKeysBox, _guideStepsBox, _guideSysBox, _aboutBox })
            {
                r.BackColor = _th.LogBg;
                r.ForeColor = _th.Text;
            }

            StyleTabs();
            CheckEnvironment();
            _headerPanel.Invalidate();
        }

        private void CheckEnvironment()
        {
            string localRoot = Path.Combine(_exeDir, "card", "nzeus", "nzroot.img");
            if (File.Exists(localRoot))
            {
                _statusLocal.Text = "LOCAL IMAGE: FOUND (card\\nzeus\\nzroot.img)";
                _statusLocal.ForeColor = _th.Dark ? _th.Lime : Color.FromArgb(20, 110, 40);
            }
            else
            {
                _statusLocal.Text = "MODE: PORTABLE (fetches scripts & updates from GitHub)";
                _statusLocal.ForeColor = _th.Text;
            }
            if (string.IsNullOrEmpty(_statusRemote.Text))
                _statusRemote.Text = "Latest release: checking...";
            _statusRemote.ForeColor = _th.Muted;
        }

        private void FetchLatestReleaseAsync()
        {
            Task.Run(() =>
            {
                try
                {
                    HttpWebRequest req = (HttpWebRequest)WebRequest.Create(ApiReleaseUrl);
                    req.UserAgent = "Project-Arcadia-Manager";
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
                            _statusRemote.Text = "GitHub release: " + tag + (hasImg ? "  [nzroot.img ready]" : "  [no nzroot.img asset yet]");
                            Log("Latest release: " + tag + (hasImg ? " (auto-update ready)." : " (upload nzroot.img to enable auto-update)."));
                        }));
                    }
                }
                catch
                {
                    Invoke((Action)(() => _statusRemote.Text = "GitHub release: offline / not published yet"));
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
                wc.Headers.Add("User-Agent", "Project-Arcadia-Manager");
                Log("Fetching NzeusCard.psm1...");
                wc.DownloadFile(RawInstallerBase + "NzeusCard.psm1", Path.Combine(tempDir, "NzeusCard.psm1"));
                Log("Fetching " + scriptName + "...");
                wc.DownloadFile(RawInstallerBase + scriptName, Path.Combine(tempDir, scriptName));
                if (scriptName == "close-card.ps1")
                {
                    Log("Fetching fetch-covers.ps1...");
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
                    Process.Start(psi);
                    Log("Opened " + scriptName + ".");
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
                Log("Opening " + localPdf);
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
            if (InvokeRequired) { Invoke((Action)(() => Log(line))); return; }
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
