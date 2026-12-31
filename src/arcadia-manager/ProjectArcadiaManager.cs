using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Net;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Windows.Forms;
using System.Reflection;

[assembly: AssemblyTitle("Project Arcadia Manager")]
[assembly: AssemblyDescription("Desktop companion tool for Project Arcadia handheld OS (HiChip E3100, Allwinner A33, Rockchip RK3326).")]
[assembly: AssemblyCompany("Project Arcadia")]
[assembly: AssemblyProduct("Project Arcadia Manager")]
[assembly: AssemblyCopyright("Copyright (c) 2026 Project Arcadia (GNU GPLv3)")]
[assembly: AssemblyVersion("2.2.3.0")]
[assembly: AssemblyFileVersion("2.2.3.0")]
[assembly: AssemblyInformationalVersion("2.2.3.0")]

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
                Bg = Color.FromArgb(255, 251, 240),
                Card = Color.FromArgb(255, 255, 255),
                Border = Color.FromArgb(17, 17, 17),
                Shadow = Color.FromArgb(17, 17, 17),
                Text = Color.FromArgb(17, 17, 17),
                Muted = Color.FromArgb(72, 72, 78),
                HeaderBg = Color.FromArgb(255, 224, 71),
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
                Bg = Color.FromArgb(20, 20, 24),
                Card = Color.FromArgb(32, 32, 40),
                Border = Color.FromArgb(245, 242, 235),
                Shadow = Color.FromArgb(0, 0, 0),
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
            Color clearCol = Color.White;
            Control cur = Parent;
            while (cur != null)
            {
                if (cur.BackColor.A == 255 && cur.BackColor != Color.Transparent) { clearCol = cur.BackColor; break; }
                cur = cur.Parent;
            }
            g.Clear(clearCol);

            int ox = _down ? ShadowOffset - 1 : (_hover ? 1 : 0);
            int oy = _down ? ShadowOffset - 1 : (_hover ? 1 : 0);
            Rectangle shadowRect = new Rectangle(ShadowOffset, ShadowOffset, Width - ShadowOffset - 2, Height - ShadowOffset - 2);
            Rectangle bodyRect = new Rectangle(ox, oy, Width - ShadowOffset - 2, Height - ShadowOffset - 2);

            Color effFill = Enabled ? FillColor : Color.FromArgb(205, 205, 205);
            Color effInk = Enabled ? InkColor : Color.FromArgb(115, 115, 115);
            Color effShadow = Enabled ? ShadowColor : Color.FromArgb(150, 150, 150);
            Color effBorder = Enabled ? BorderColor : Color.FromArgb(150, 150, 150);

            using (GraphicsPath sp = RoundedPath(shadowRect, 8))
            using (Brush sb = new SolidBrush(effShadow))
                g.FillPath(sb, sp);

            using (GraphicsPath bp = RoundedPath(bodyRect, 8))
            using (Brush bb = new SolidBrush(effFill))
            using (Pen pen = new Pen(effBorder, 2.2f))
            {
                g.FillPath(bb, bp);
                g.DrawPath(pen, bp);
            }

            if (string.IsNullOrEmpty(Subtitle))
            {
                TextRenderer.DrawText(g, Text, Font, bodyRect, effInk,
                    TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
            }
            else
            {
                Rectangle topR = new Rectangle(bodyRect.X + 12, bodyRect.Y + 6, bodyRect.Width - 20, 20);
                Rectangle botR = new Rectangle(bodyRect.X + 12, bodyRect.Y + 25, bodyRect.Width - 20, 16);
                TextRenderer.DrawText(g, Text, Font, topR, effInk, TextFormatFlags.Left | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
                using (Font subF = new Font("Segoe UI", 7.8f, FontStyle.Regular))
                {
                    Color sc = Color.FromArgb(Enabled ? 200 : 170, effInk);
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
            Color clearCol = Color.White;
            Control cur = Parent;
            while (cur != null)
            {
                if (cur.BackColor.A == 255 && cur.BackColor != Color.Transparent) { clearCol = cur.BackColor; break; }
                cur = cur.Parent;
            }
            g.Clear(clearCol);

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

    public class DeviceProfile
    {
        public string Id;
        public string Name;
        public string Arch;
        public int RamMb;
        public string Gpu;
        public string VulkanStatus = "none"; // none | conditional | supported
        public string MaxSystem;
        public string J2meEngine;
        public string J2meFileRel;     // repo-relative path under main/
        public string NativeBaseRel;   // repo-relative prefix for .arc files
        public string OverlayPortDir;  // e.g. ports/r36s-rk3326
        public string InstallationType = "overlay"; // full-image | overlay | planned
        public string SupportStatus = "currently-working-on";
        public bool HardwareTested;
        public string[] NativeGames = new string[0];
        public string Notes = "";
        public bool IsImageOs { get { return InstallationType == "full-image"; } }
        public bool Vulkan { get { return VulkanStatus == "conditional" || VulkanStatus == "supported"; } }
    }

    public class StoreItem
    {
        public string Id;
        public string Title;
        public string Category; // native, core, fantasy, java
        public string Badge;
        public string Size;
        public string Desc;
        public string FileRel;   // repo-relative file path under store/ (or repo root if starts with "ports/")
        public string DestSub;   // destination subpath inside <SD>\nzeus\games\ (e.g., roms\native\2048.arc or cores\retro-stella2014\stella2014_libretro.so)
        public string CoverRel;  // optional repo-relative cover PNG under store/
        public string CoverDest; // optional cover dest under <SD>\nzeus\games\
        public bool InfoOnly;
        public bool BuiltIn;     // pre-installed/built into OS (shown as INSTALLED below uninstalled items)
        public int MinRamMb;     // optional headroom hint
        public bool MipsOnly;    // true for HiChip MIPS-only prebuilt libretro cores
        public string TargetArch;     // "", "mipsel", "armv7hf", or "aarch64"
        public string DownloadUrl;    // optional pinned GitHub Release download URL
        public string ExpectedSha256; // optional strict SHA-256 verification for DownloadUrl
        public bool IsZipCore;        // true when DownloadUrl is a .zip containing one libretro .so
    }

    public class MainForm : Form
    {
        private const string RepoOwner = "mehuljain866";
        private const string RepoName = "Project-Arcadia";
        private const string RepoUrl = "https://github.com/" + RepoOwner + "/" + RepoName;
        private const string ReleasesUrl = RepoUrl + "/releases/latest";
        private const string ApiReleaseUrl = "https://api.github.com/repos/" + RepoOwner + "/" + RepoName + "/releases/latest";
        private const string RawRepoBase = "https://raw.githubusercontent.com/" + RepoOwner + "/" + RepoName + "/main/";
        private const string RawInstallerBase = RawRepoBase + "more/installer/";
        private const string RawStoreBase = RawRepoBase + "store/";
        private const string RawVersionJsonUrl = RawRepoBase + "more/version.json";
        private Panel _devBar;
        private Label _devTitleLbl, _devSpecLbl;
        private ComboBox _devCombo;
        private NeoButton _devCfgBtn;
        private DeviceProfile[] _deviceProfiles;
        private int _activeDevIdx = 0;
        private int _customRamMb = 128;
        private bool _hasSavedConsoleSpec = false;
        private const string AppDownloadFallbackUrl = RepoUrl + "/releases/latest/download/Project.Arcadia.Manager.exe";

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
        private Panel _pageStore;
        private Panel _pageSaves;
        private Panel _pageScreen;
        private Panel _pageTools;
        private Panel _pageDeck;
        private Panel _pageCinema;
        private Panel _pageWeb;
        private Panel _pageGuide;
        private Panel _pageAbout;
        private Panel _pageN64;

        private NeoCard _cardOs, _cardGame, _cardTool, _cardLog;
        private NeoCard _cardCinGrab, _cardCinQueue;
        private NeoCard _cardN64Rom, _cardN64Opt;

        // N64 ROM Builder Lab (HiChip E3100 local-only inspector & recipe generator)
        private byte[] _n64RomBytes;
        private string _n64SrcPath = "", _n64Title = "", _n64Code = "", _n64Region = "", _n64Sha1 = "", _n64Sha256 = "", _n64Fmt = "", _n64OutDir = "";
        private uint _n64Crc1 = 0, _n64Crc2 = 0;
        private int _n64RomVer = 0;
        private bool _n64IsSm64Us = false;
        private Label _n64DeviceLbl, _n64RomInfoLbl, _n64BudgetLbl, _n64StatusLbl, _n64MaxOptLbl;
        private NeoButton _n64PickBtn, _n64PrepareBtn, _n64SyncBtn, _n64OpenDirBtn;
        private ProgressBar _n64ProgBar;
        private RichTextBox _n64TermBox;

        // Offline Cinema / ArcadiaFlix state (saved to games\cinema\, never videos\)
        private string _ytDlpPath = "";
        private string _cinPosterUrl = "", _cinBackdropUrl = "", _cinImdbId = "", _cinYear = "", _cinRating = "", _cinGenres = "", _cinCast = "", _cinOverview = "";
        private string _cinEpTitleFetched = "", _cinEpOverviewFetched = "", _cinEpDurFetched = "";
        private TextBox _cinUrlBox, _cinRefBox, _cinTitleBox, _cinEpTitleBox;
        private ComboBox _cinKindBox;
        private NumericUpDown _cinSeasonNum, _cinEpNum;
        private PictureBox _cinPosterPic;
        private Label _cinMetaLbl, _cinStatusLbl, _cinTargetLbl, _cinToolLbl;
        private NeoButton _cinFetchBtn, _cinGrabBtn, _cinSyncBtn, _cinRefreshBtn, _cinDelBtn;
        private ListBox _cinQueueList;
        private List<string> _cinQueueDirs = new List<string>();
        private Panel _updBanner;
        private Label _updBannerLbl;
        private NeoButton _btnCheckUpd, _btnUpdateApp;
        private string _latestAppVer = "";
        private string _latestAppUrl = AppDownloadFallbackUrl;
        private string _latestAppSha = "";
        private string _latestOsTag = "";
        private string _latestOsVer = "";
        private string _latestOsSha = "";
        private long _latestOsGzBytes = 0;
        private bool _appUpdateAvail = false;
        private NeoCard _cardSavesPlay, _cardSavesSlots;
        private NeoCard _cardScrCfg, _cardScrPrev;
        private NeoCard _cardVideoConv, _cardWpMaker;
        private NeoCard _cardDeckGrid, _cardDeckEdit;

        // Custom Stream Deck Macro Editor & Visual R36S Console Map state
        private class DeckTile { public string Label = "", Sub = "", Kind = "KEY", Value = "0x00 0x00"; }
        private class DeckHitZone { public int Id; public string Name; public Rectangle Rect; public bool IsCircle; public Color Accent; }
        private class DeckConsoleCanvas : Panel
        {
            public DeckConsoleCanvas() { DoubleBuffered = true; ResizeRedraw = true; Cursor = Cursors.Hand; }
        }
        private List<DeckTile> _deckTiles = new List<DeckTile>();
        private DeckConsoleCanvas _deckConsoleCanvas;
        private List<DeckHitZone> _deckHitZones = new List<DeckHitZone>();
        private int _deckHoverId = -1;
        private NeoButton[] _deckExtraBtns = new NeoButton[2]; // tiles 6 & 7 (extra slots)
        private int _deckSelIdx = 0; // 0..11 = button tiles, 100 = L-STICK, 101 = R-STICK
        private string _deckLStickDial = "VOL";
        private string _deckRStickDial = "MOUSE";
        private Panel _deckMacroPanel, _deckDialPanel;
        private Label _deckDialTitleLbl, _deckDialDescLbl, _deckDialNoteLbl;
        private ComboBox _deckDialModeBox;
        private NeoButton _deckDialApplyBtn;
        private TextBox _deckLabelBox, _deckSubBox, _deckValBox;
        private ComboBox _deckKindBox;
        private Label _deckStatusLbl, _deckTargetLbl, _deckHelpLbl;
        private NeoButton _deckApplyBtn, _deckResetBtn, _deckSaveBtn;
        private NeoButton _deckPickAppBtn, _deckBrowseExeBtn, _deckTestAppBtn;
        private NeoButton[] _deckInsertBtns;
        private static readonly string[] _deckDialCodes = { "OFF", "VOL", "SCROLL", "MOUSE", "BRIGHT" };
        private static readonly string[] _deckDialNames = { "Off (Normal)", "PC Volume Dial", "PC Scroll Dial", "PC Mouse Cursor", "Brightness Dial" };

        // PC 2nd Screen Mirror state + Auto-Connect + Live Deck Macros over TCP
        private volatile bool _scrRunning = false;
        private volatile bool _scrAutoProbing = false;
        private TextBox _scrIpBox;
        private ComboBox _scrSrcBox, _scrFpsBox;
        private NumericUpDown _scrX, _scrY, _scrW, _scrH;
        private CheckBox _scrAutoChk;
        private NeoButton _scrDetectBtn, _scrCenterBtn, _scrStartBtn, _scrWinDispBtn, _scrFullBtn;
        private NeoButton _scrModeMirrorBtn, _scrModeSecondBtn;
        private NeoButton _mirDetectBtn, _mirStartBtn;
        private Panel _scrModeBar, _mirPanel;
        private Label _scrStatusLbl, _scrInfoLbl, _scrIpLbl, _scrSrcLbl, _scrFpsLbl, _scrRegLbl;
        private Label _mirInfoLbl, _mirIpLbl, _mirStatusLbl;
        private TextBox _mirIpBox;
        private CheckBox _mirAutoChk;
        private SharpCanvas _scrPrevPic, _scrFullPic;
        private Form _scrFullForm;
        private System.Windows.Forms.Timer _scrAutoTimer;
        private bool _scrMirrorMode = true;
        private volatile bool _mirRunning = false;
        private volatile bool _mirAutoProbing = false;
        private readonly object _mirLock = new object();
        private Bitmap _mirBmp;
        private int[] _mirArgb;
        private int _mirW, _mirH;

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        private static extern void keybd_event(byte bVk, byte bScan, uint dwFlags, UIntPtr dwExtraInfo);
        [System.Runtime.InteropServices.DllImport("user32.dll")]
        private static extern void mouse_event(uint dwFlags, int dx, int dy, int dwData, UIntPtr dwExtraInfo);
        private NeoCard _cardWebCatch, _cardWebSaved;
        private NeoCard _cardGuideSteps, _cardGuideKeys, _cardGuideSystems, _cardAboutInfo;

        // Playtime & Save-States Sync state
        private class StatTimeRow { public string Sys = "", Stem = "", FullPath = ""; public uint Seconds; }
        private class StatSlotRow { public string Sys = "", Stem = "", LocalDir = ""; public int Slot; public uint Bytes; public bool HasThumb; }
        private List<StatTimeRow> _statRows = new List<StatTimeRow>();
        private List<StatSlotRow> _slotRows = new List<StatSlotRow>();
        private string _statLastGamePath = "";
        private int _statActiveSlot = 1;
        private string _savesMtpCacheDir = "";
        private Label _savesSummaryLbl, _savesTargetLbl, _savesStatusLbl;
        private ListView _savesTimeList, _savesSlotList;
        private PictureBox _savesThumbPic;
        private NeoButton _savesRefreshBtn, _savesPushBtn, _savesBackupBtn;
        private NeoButton _savesSetLastBtn, _savesEditBtn, _savesResetBtn;
        private NeoButton _savesImportBtn, _savesExportBtn, _savesDelSlotBtn;

        // Web Catcher state
        private TextBox _webUrlBox;
        private CheckBox _webFollowChk;
        private NeoButton _webFetchBtn, _webImportBtn, _webRefreshBtn, _webDelBtn;
        private Label _webStatusLbl, _webTargetLbl;
        private ListBox _webListBox;
        private List<string> _webSavedPaths = new List<string>();

        // Tools state (Video Converter + Wallpaper Maker)
        private string _vidSrcPath = "";
        private string _ffmpegPath = "";
        private Label _vidFileLbl, _vidStatusLbl, _vidFfmpegLbl;
        private CheckBox _vidSendChk;
        private NeoButton _vidPickBtn, _vidConvBtn;
        private string _wpSrcPath = "";
        private Bitmap _wpOriginal = null;
        private Bitmap _wpPreview = null;
        private PictureBox _wpPic;
        private TrackBar _wpBlurBar, _wpDimBar;
        private Label _wpStatusLbl, _wpBlurLbl, _wpDimLbl;
        private NeoButton _wpPickBtn, _wpSaveBtn, _wpSendBtn;
        private NeoButton[] _actionBtns;
        private NeoButton[] _accentBtns;
        private RichTextBox _logBox, _guideKeysBox, _guideStepsBox, _guideSysBox, _aboutBox;
        private Panel _logProgPanel;
        private ProgressBar _logProgBar;
        private Label _logProgLbl;
        private volatile bool _logScriptRunning;

        // Store state
        private string _storeFilter = "all";
        private string _detectedSdRoot = "";
        private bool _detectedMtp = false;
        private Label _storeTargetLbl;
        private Label _storeStatusLbl;
        private FlowLayoutPanel _storeList;
        private NeoButton[] _filterBtns;
        private List<StoreItem> _storeItems = new List<StoreItem>();
        private List<NeoCard> _storeCards = new List<NeoCard>();
        private List<NeoButton> _storeInstallBtns = new List<NeoButton>();
        private List<Label> _storeDescLbls = new List<Label>();

        public MainForm(string startupAction = "")
        {
            _exeDir = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\', '/');
            ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;

            Text = IsRunningAsAdmin() ? "Project Arcadia Manager (Admin)" : "Project Arcadia Manager";
            Size = new Size(1020, 710);
            MinimumSize = new Size(940, 640);
            StartPosition = FormStartPosition.CenterScreen;
            Font = new Font("Segoe UI", 9.5f, FontStyle.Regular);
            Icon = CreateAppIcon();

            InitDefaultStoreCatalog();
            BuildUi();
            ApplyTheme();
            OnDeviceProfileChanged();
            CheckEnvironment();
            DetectTargetAsync();
            FetchLatestReleaseAsync();
            // Prompt first-time users to pick their exact console processor & RAM (MB)
            Shown += (s, e) =>
            {
                if (!string.IsNullOrEmpty(startupAction))
                {
                    BeginInvoke((Action)(() => RunScriptAsync(startupAction, startupAction != "sync-covers-usb.ps1", false)));
                    return;
                }
                if (!_hasSavedConsoleSpec && Environment.GetEnvironmentVariable("ARCADIA_SKIP_WIZARD") != "1")
                {
                    BeginInvoke((Action)(() => ShowConsoleSetupDialog(true)));
                }
            };
        }

        private static bool IsRunningAsAdmin()
        {
            try
            {
                var id = System.Security.Principal.WindowsIdentity.GetCurrent();
                return new System.Security.Principal.WindowsPrincipal(id).IsInRole(System.Security.Principal.WindowsBuiltInRole.Administrator);
            }
            catch { return false; }
        }

        private string GetPrefsPath()
        {
            string dir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "ProjectArcadia");
            Directory.CreateDirectory(dir);
            return Path.Combine(dir, "console_spec.txt");
        }

        private void SaveSelectedDeviceId(string id)
        {
            try { File.WriteAllText(GetPrefsPath(), "profile=" + (id ?? "") + "\nram_mb=" + _customRamMb + "\n"); } catch { }
        }

        private string LoadSelectedDeviceId()
        {
            _hasSavedConsoleSpec = false;
            try
            {
                string p = GetPrefsPath();
                if (File.Exists(p))
                {
                    string pid = "";
                    foreach (string ln in File.ReadAllLines(p))
                    {
                        if (ln.StartsWith("profile=")) { pid = ln.Substring(8).Trim(); _hasSavedConsoleSpec = true; }
                        else if (ln.StartsWith("ram_mb=")) { int r; if (int.TryParse(ln.Substring(7).Trim(), out r) && r >= 64 && r <= 8192) _customRamMb = r; }
                    }
                    return pid;
                }
            }
            catch { }
            return "";
        }

        private string ComputeHeadroomSummary(DeviceProfile d, int ramMb)
        {
            if (d.InstallationType == "planned") return "Planned (not yet supported)";
            if (d.Arch == "mipsel")
                return ramMb >= 256 ? "8/16-bit, PS1, J2ME (MIPS32 JIT)" : "8/16-bit, PS1 (selected), J2ME (MIPS32 JIT)";
            if (d.Arch == "armv7hf")
                return ramMb >= 512 ? "8/16-bit, PS1, light N64/DC, J2ME" : "8/16-bit, light PS1, J2ME (low RAM)";
            // aarch64
            if (ramMb < 512) return "8/16-bit, PS1, J2ME (low RAM)";
            if (ramMb < 1024) return "PS1, light N64/DC, J2ME (ARM64 JIT)";
            return "PS1, N64, DC, PSP (1x), NDS, J2ME (ARM64 JIT)";
        }

        private void ShowConsoleSetupDialog(bool firstRun)
        {
            if (_deviceProfiles == null || _deviceProfiles.Length == 0) InitDeviceProfiles();
            Form dlg = new Form
            {
                Text = firstRun ? "Welcome — Select Your Console Specifications" : "Configure Console Specifications",
                Size = new Size(560, 390),
                FormBorderStyle = FormBorderStyle.FixedDialog,
                StartPosition = FormStartPosition.CenterParent,
                MaximizeBox = false,
                MinimizeBox = false,
                BackColor = _th.Bg,
                ForeColor = _th.Text,
                Font = new Font("Segoe UI", 9.0f)
            };

            Label hdr = new Label
            {
                Text = "Choose your handheld's processor & RAM (MB).\r\nThe Manager locks out incompatible tools and Store cores to prevent cross-contamination.",
                Location = new Point(20, 16), Size = new Size(508, 42), Font = new Font("Segoe UI", 9.0f, FontStyle.Bold), ForeColor = _th.Text
            };
            Label socLbl = new Label { Text = "PROCESSOR / BOARD:", Location = new Point(20, 72), AutoSize = true, Font = new Font("Segoe UI", 8.4f, FontStyle.Bold), ForeColor = _th.Text };
            ComboBox socBox = new ComboBox { Location = new Point(20, 92), Size = new Size(504, 26), DropDownStyle = ComboBoxStyle.DropDownList, Font = new Font("Segoe UI", 9.2f, FontStyle.Bold) };
            foreach (var dp in _deviceProfiles) socBox.Items.Add(dp.Name);
            socBox.SelectedIndex = _activeDevIdx;

            Label ramLbl = new Label { Text = "MEMORY / RAM (MB):", Location = new Point(20, 134), AutoSize = true, Font = new Font("Segoe UI", 8.4f, FontStyle.Bold), ForeColor = _th.Text };
            NumericUpDown ramNum = new NumericUpDown { Location = new Point(20, 154), Size = new Size(140, 26), Minimum = 64, Maximum = 8192, Increment = 128, Value = Math.Max(64, Math.Min(8192, _customRamMb)), Font = new Font("Consolas", 10.0f, FontStyle.Bold) };
            Label ramHint = new Label { Text = "MB  (common: 128, 256, 512, 1024, 2048)", Location = new Point(168, 158), AutoSize = true, ForeColor = _th.Muted };

            Label preLbl = new Label { Text = "QUICK PRESETS:", Location = new Point(20, 194), AutoSize = true, Font = new Font("Segoe UI", 8.0f, FontStyle.Bold), ForeColor = _th.Muted };
            int px = 20;
            for (int i = 0; i < _deviceProfiles.Length; i++)
            {
                int idx = i;
                DeviceProfile p = _deviceProfiles[i];
                string shortLbl = p.Id.Contains("hichip") ? "E3100 128M" : (p.Id.Contains("a33") ? "A33 512M" : (p.Id.Contains("rk3326") ? "RK3326 1G" : "RK3566 1G"));
                Button pb = new Button { Text = shortLbl, Location = new Point(px, 214), Size = new Size(118, 28), FlatStyle = FlatStyle.Flat, BackColor = _th.Card, ForeColor = _th.Text };
                pb.Click += (s, e) => { socBox.SelectedIndex = idx; ramNum.Value = p.RamMb; };
                dlg.Controls.Add(pb);
                px += 126;
            }

            Label preview = new Label
            {
                Location = new Point(20, 250), Size = new Size(504, 56), BorderStyle = BorderStyle.FixedSingle,
                Padding = new Padding(8, 5, 8, 4), BackColor = _th.Card, ForeColor = _th.Text, Font = new Font("Consolas", 8.0f)
            };
            Action updPrev = () =>
            {
                DeviceProfile d = _deviceProfiles[socBox.SelectedIndex];
                string st = d.HardwareTested ? "HARDWARE-TESTED" : (d.InstallationType == "planned" ? "PLANNED (READ-ONLY)" : "EXPERIMENTAL OVERLAY");
                string bootNote = d.IsImageOs
                    ? "Boot file: uses stock Bubbles.scr (or rescue-board.scr); auto-updates nzroot.img.gz"
                    : (d.InstallationType == "planned"
                        ? "Boot file: not started yet"
                        : (d.Id.Contains("a33")
                            ? "Boot file: NO script.bin/.dtb needed — overlay keeps your stock OS boot files"
                            : "Boot file: NO .dtb needed — overlay keeps your existing OS boot files"));
                preview.Text = "Status: " + st + "  |  Arch: " + d.Arch + "  |  Vulkan: " + d.VulkanStatus +
                               "\r\nHeadroom: " + ComputeHeadroomSummary(d, (int)ramNum.Value) +
                               "\r\n" + bootNote;
            };
            socBox.SelectedIndexChanged += (s, e) => { ramNum.Value = _deviceProfiles[socBox.SelectedIndex].RamMb; updPrev(); };
            ramNum.ValueChanged += (s, e) => updPrev();
            updPrev();

            Button btnOk = new Button { Text = "SAVE & CUSTOMIZE MANAGER", Location = new Point(280, 310), Size = new Size(244, 34), BackColor = _th.Mint, ForeColor = Color.FromArgb(17, 17, 17), FlatStyle = FlatStyle.Flat, Font = new Font("Segoe UI", 8.8f, FontStyle.Bold) };
            btnOk.Click += (s, e) =>
            {
                _activeDevIdx = socBox.SelectedIndex;
                _customRamMb = (int)ramNum.Value;
                _hasSavedConsoleSpec = true;
                SaveSelectedDeviceId(_deviceProfiles[_activeDevIdx].Id);
                if (_devCombo != null && _devCombo.SelectedIndex != _activeDevIdx) _devCombo.SelectedIndex = _activeDevIdx;
                else OnDeviceProfileChanged();
                dlg.DialogResult = DialogResult.OK;
                dlg.Close();
            };

            dlg.Controls.AddRange(new Control[] { hdr, socLbl, socBox, ramLbl, ramNum, ramHint, preLbl, preview, btnOk });
            dlg.ShowDialog(this);
        }

        private DeviceProfile[] TryLoadDevicesJson()
        {
            try
            {
                string json = null;
                string local = Path.Combine(_exeDir, "more", "devices.json");
                if (File.Exists(local)) json = File.ReadAllText(local);
                else
                {
                    string alt = Path.Combine(_exeDir, "repo", "more", "devices.json");
                    if (File.Exists(alt)) json = File.ReadAllText(alt);
                }
                if (string.IsNullOrEmpty(json))
                {
                    using (Stream rs = System.Reflection.Assembly.GetExecutingAssembly().GetManifestResourceStream("ArcadiaDevices.json"))
                    {
                        if (rs != null)
                        {
                            using (StreamReader sr = new StreamReader(rs, System.Text.Encoding.UTF8))
                                json = sr.ReadToEnd();
                        }
                    }
                }
                if (string.IsNullOrEmpty(json)) return null;

                var ser = new System.Web.Script.Serialization.JavaScriptSerializer();
                var root = ser.Deserialize<Dictionary<string, object>>(json);
                if (root == null || !root.ContainsKey("devices")) return null;
                var rawList = root["devices"] as System.Collections.ArrayList;
                if (rawList == null) return null;

                var list = new List<DeviceProfile>();
                foreach (var obj in rawList)
                {
                    var d = obj as Dictionary<string, object>;
                    if (d == null) continue;
                    string inst = d.ContainsKey("installation_type") ? Convert.ToString(d["installation_type"]) : "overlay";
                    var caps = d.ContainsKey("capabilities") ? (d["capabilities"] as Dictionary<string, object>) : null;
                    string vk = (caps != null && caps.ContainsKey("vulkan")) ? Convert.ToString(caps["vulkan"]) : "none";
                    var ng = new List<string>();
                    if (d.ContainsKey("native_games") && d["native_games"] is System.Collections.ArrayList)
                    {
                        foreach (var g in (System.Collections.ArrayList)d["native_games"])
                            ng.Add(Convert.ToString(g));
                    }
                    list.Add(new DeviceProfile
                    {
                        Id = d.ContainsKey("id") ? Convert.ToString(d["id"]) : "",
                        Name = d.ContainsKey("name") ? Convert.ToString(d["name"]) : "",
                        Arch = d.ContainsKey("architecture") ? Convert.ToString(d["architecture"]) : "",
                        RamMb = d.ContainsKey("ram_mb") ? Convert.ToInt32(d["ram_mb"]) : 128,
                        Gpu = d.ContainsKey("gpu") ? Convert.ToString(d["gpu"]) : "",
                        VulkanStatus = vk,
                        MaxSystem = d.ContainsKey("max_system") ? Convert.ToString(d["max_system"]) : "",
                        J2meEngine = d.ContainsKey("j2me_engine") ? Convert.ToString(d["j2me_engine"]) : "",
                        J2meFileRel = d.ContainsKey("j2me_core_rel") ? Convert.ToString(d["j2me_core_rel"]) : "",
                        NativeBaseRel = d.ContainsKey("native_base_rel") ? Convert.ToString(d["native_base_rel"]) : "",
                        OverlayPortDir = d.ContainsKey("overlay_dir") ? Convert.ToString(d["overlay_dir"]) : "",
                        InstallationType = inst,
                        SupportStatus = d.ContainsKey("support_status") ? Convert.ToString(d["support_status"]) : "currently-working-on",
                        HardwareTested = d.ContainsKey("hardware_tested") && Convert.ToBoolean(d["hardware_tested"]),
                        NativeGames = ng.ToArray(),
                        Notes = d.ContainsKey("notes") ? Convert.ToString(d["notes"]) : ""
                    });
                }
                return list.Count > 0 ? list.ToArray() : null;
            }
            catch { return null; }
        }

        private void InitDeviceProfiles()
        {
            var loaded = TryLoadDevicesJson();
            if (loaded != null)
            {
                _deviceProfiles = loaded;
            }
            else
            {
                // Minimal offline safety fallback ONLY when more/devices.json is missing
                _deviceProfiles = new[]
                {
                    new DeviceProfile {
                        Id = "r36s-hichip-128",
                        Name = "R36S V2.7 Clone (HiChip E3100 · 128 MB · MIPS)",
                        Arch = "mipsel", RamMb = 128, Gpu = "None (software /dev/fb0)", VulkanStatus = "none",
                        MaxSystem = "PS1 (selected) + J2ME", J2meEngine = "MIPS32 JIT",
                        J2meFileRel = "store/j2me/nano_j2me_libretro.so",
                        NativeBaseRel = "store/native/",
                        OverlayPortDir = "ports/r36s-hichip",
                        InstallationType = "full-image", SupportStatus = "hardware-tested", HardwareTested = true,
                        NativeGames = new[] { "2048.arc", "blocks.arc", "breaker.arc", "mines.arc", "skyhop.arc", "snake.arc" },
                        Notes = "Offline fallback profile (more/devices.json not found)."
                    }
                };
            }
            string savedId = LoadSelectedDeviceId();
            _activeDevIdx = 0;
            for (int i = 0; i < _deviceProfiles.Length; i++)
                if (_deviceProfiles[i].Id == savedId) { _activeDevIdx = i; break; }
            if (!_hasSavedConsoleSpec && _deviceProfiles.Length > 0)
                _customRamMb = _deviceProfiles[_activeDevIdx].RamMb;
        }

        private DeviceProfile ActiveDevice()
        {
            if (_deviceProfiles == null || _deviceProfiles.Length == 0) InitDeviceProfiles();
            if (_activeDevIdx < 0 || _activeDevIdx >= _deviceProfiles.Length) _activeDevIdx = 0;
            return _deviceProfiles[_activeDevIdx];
        }

        private void ApplyDeviceActionGating()
        {
            if (_actionBtns == null || _actionBtns.Length < 12) return;
            DeviceProfile d = ActiveDevice();
            bool img = d.IsImageOs;
            bool isA33 = d.Id.Contains("a33");
            bool planned = (d.InstallationType == "planned");
            // _actionBtns: 0=Update, 1=Install, 2=NewCard, 3=Restore, 4=Open, 5=Close, 6=Sync, 7=Add, 8=Fix, 9=Logs, 10=Pdf, 11=Rel
            int[] hiChipOnly = { 0, 2, 3, 4, 5, 6, 7, 8, 9 };
            string[] hiChipSubs = {
                "OS-only upgrade from GitHub Releases", "",
                "Set up an empty microSD card", "Revert card back to original system",
                "Unlock & open SD in File Explorer", "Fetch box art & lock safely",
                "Download 200x200 box art via MTP/SD", "Copy ROMs from local games\\ folder",
                "Repair scrambled R36S boot sector", "Export boot/debug logs from card"
            };
            foreach (int idx in hiChipOnly)
            {
                _actionBtns[idx].Enabled = img;
                _actionBtns[idx].Subtitle = img ? hiChipSubs[idx] : "HiChip E3100 only (locked)";
                _actionBtns[idx].Invalidate();
            }
            // Enable safe lossless TFGPT001 Open/Close on Allwinner A33 (RD36_V1.2)
            if (isA33)
            {
                _actionBtns[4].Text = "Open Card (TFGPT001)";
                _actionBtns[4].Subtitle = "Unlock RD36_V1.2 FAT32 partitions";
                _actionBtns[4].Enabled = true;
                _actionBtns[4].Invalidate();
                _actionBtns[5].Text = "Close Card (TFGPT001)";
                _actionBtns[5].Subtitle = "Restore TFGPT001 lock safely";
                _actionBtns[5].Enabled = true;
                _actionBtns[5].Invalidate();
            }
            else
            {
                _actionBtns[4].Text = "Open Card (Mount)";
                _actionBtns[5].Text = "Close Card + Covers";
                _actionBtns[4].Invalidate();
                _actionBtns[5].Invalidate();
            }
            _actionBtns[1].Text = img ? "Install / Reinstall OS" : (planned ? "Planned (Not Ready)" : "Install Arcadia Port");
            _actionBtns[1].Subtitle = img ? "Full install on existing R36S card" : (planned ? "Future target — no binaries yet" : "Download non-destructive " + d.Arch + " overlay");
            _actionBtns[1].Enabled = !planned;
            _actionBtns[1].Invalidate();
        }

        private void RefreshGuideAndAboutForDevice()
        {
            DeviceProfile d = ActiveDevice();
            string st = d.HardwareTested ? "HARDWARE-TESTED" : "CURRENTLY WORKING ON (EXPERIMENTAL — UNTESTED ON HARDWARE)";
            if (_guideStepsBox != null)
            {
                if (d.IsImageOs)
                {
                    _guideStepsBox.Text =
                        "ACTIVE TARGET: " + d.Name + "\r\nSTATUS: " + st + "\r\n\r\n" +
                        "BOOT FILE (R36S V2.7 HICHIP):\r\n" +
                        "- Updating an existing card? NO boot file needed — click [Update OS].\r\n" +
                        "- New blank SD card? Manager reads your stock cubegm\\Bubbles.scr\r\n" +
                        "  (or uses built-in rescue-board.scr if you lost your original card).\r\n\r\n" +
                        "FIRST-TIME / REINSTALL:\r\n" +
                        "1. Download nzroot.img.gz (from release v2.1.5 -> extract nzroot.img)\r\n" +
                        "   and nzdata.img (from release v2.0) into card\\nzeus\\.\r\n" +
                        "2. Existing R36S card: [Install / Reinstall OS].\r\n" +
                        "   Blank microSD card: [New Blank SD Card].\r\n\r\n" +
                        "SAFE UPDATE (NO DATA LOST):\r\n" +
                        "- Click [Update OS (Keep Data)]. Downloads nzroot.img.gz (v2.1.5),\r\n" +
                        "  verifies SHA-256, and keeps ROMs, saves, videos & photos.\r\n\r\n" +
                        "STORE TAB:\r\n" +
                        "- Installs native C MIPS games, extra cores & nano_j2me (MIPS32 JIT).";
                }
                else
                {
                    string bf = d.Id.Contains("a33") ? "script.bin / .dtb" : ".dtb";
                    _guideStepsBox.Text =
                        "ACTIVE TARGET: " + d.Name + "\r\nSTATUS: " + st + "\r\n\r\n" +
                        "DO I NEED A BOOT / " + bf.ToUpper() + " FILE?\r\n" +
                        "- NO! Keep your existing working SD card as-is.\r\n" +
                        "- Arcadia runs as a non-destructive overlay and NEVER touches\r\n" +
                        "  your bootloader, kernel, or " + bf + " files.\r\n\r\n" +
                        "SETUP STEPS:\r\n" +
                        "1. Click [Install Arcadia Port] on ACTIONS to download the\r\n" +
                        "   " + d.Arch + " overlay bundle (arcadia-home, arcadia-screen,\r\n" +
                        "   arcadia-usbhid, arcadia-bt-pad.sh, nano_j2me & 10 .arc games).\r\n" +
                        "2. Copy the folder to your console and run: sh install-overlay.sh\r\n\r\n" +
                        "SAFETY WARNING:\r\n" +
                        (d.Id.Contains("a33")
                            ? "- Open/Close Card (TFGPT001) are enabled for RD36_V1.2 A33 cards.\r\n- Fix Card, Restore Stock OS & New Blank SD stay locked for safety.\r\n"
                            : "- HiChip disk/card tools (Fix Card, Restore Stock OS, Open/Close Card)\r\n  are disabled for safety while this profile is selected.\r\n") +
                        "- Rockchip RK3326 and Allwinner A33 are NOT interchangeable!";
                }
            }
            if (_aboutBox != null)
            {
                _aboutBox.Text =
                    "PROJECT ARCADIA  |  Shared Handheld Operating Environment\r\n" +
                    "Manager Version: v" + GetCurrentAppVersionString() + "   |   Released OS Image (HiChip): v2.1.5\r\n\r\n" +
                    "ACTIVE PROFILE:\r\n" +
                    "- " + d.Name + "\r\n" +
                    "- Status: " + st + "\r\n" +
                    "- Arch / RAM: " + d.Arch + " / " + d.RamMb + " MB  |  Vulkan: " + d.VulkanStatus + "\r\n" +
                    "- J2ME Runtime: nano_j2me (" + d.J2meEngine + ")\r\n" +
                    "- Note: " + d.Notes + "\r\n\r\n" +
                    "DEVICE CATALOG:\r\n" +
                    "- Loaded from more/devices.json (single source of truth).\r\n\r\n" +
                    "LINKS:\r\n" +
                    "- Repository:  https://github.com/mehuljain866/Project-Arcadia\r\n" +
                    "- Releases:    https://github.com/mehuljain866/Project-Arcadia/releases/latest\r\n\r\n" +
                    "LICENSE & CREDIT:\r\n" +
                    "GNU GPLv3. Based on nzeuslab/nzeus-deck, SiarheiVolkau/linux-hichip & lucinhu/nano_j2me (MIT).";
            }
        }

        private void OnDeviceProfileChanged()
        {
            DeviceProfile d = ActiveDevice();
            if (_hasSavedConsoleSpec) SaveSelectedDeviceId(d.Id);
            string headroom = ComputeHeadroomSummary(d, _customRamMb);
            if (_devSpecLbl != null)
            {
                string st = d.HardwareTested ? "TESTED" : (d.InstallationType == "planned" ? "PLANNED" : "WIP");
                _devSpecLbl.Text = st + " | " + d.Arch + " | " + _customRamMb + "MB RAM | VK:" + d.VulkanStatus + " | " + headroom;
            }
            if (_subLabel != null)
                _subLabel.Text = "Project Arcadia Manager v" + GetCurrentAppVersionString() + "  —  " + d.Arch + " · " + _customRamMb + " MB RAM (" + (d.HardwareTested ? "hardware-tested" : d.SupportStatus) + ")";
            ApplyDeviceActionGating();
            InitDefaultStoreCatalog();
            if (_storeList != null) RenderStoreList();
            RefreshGuideAndAboutForDevice();
            Log("[Device] Active spec: " + d.Name + " · " + _customRamMb + " MB RAM");
        }

        private void InitDefaultStoreCatalog()
        {
            DeviceProfile dev = ActiveDevice();
            string nb = dev.NativeBaseRel;
            bool isMips = (dev.Arch == "mipsel");
            var list = new List<StoreItem>
            {
                // ==================== PORTS (Native C Games) ====================
                new StoreItem {
                    Id = "2048", Title = "2048", Category = "ports", Badge = "PORT · " + dev.Arch.ToUpper(), Size = isMips ? "15 KB" : "35–70 KB",
                    Desc = "Runs natively on " + dev.Arch + " (/dev/fb0). Light & Dark aware, saves best score.",
                    FileRel = nb + "2048.arc", DestSub = "roms\\native\\2048.arc",
                    CoverRel = "covers/native/2048.png", CoverDest = "covers\\native\\2048.png"
                },
                new StoreItem {
                    Id = "blocks", Title = "Arcadia Blocks", Category = "ports", Badge = "PORT · " + dev.Arch.ToUpper(), Size = isMips ? "17 KB" : "30–69 KB",
                    Desc = "Native falling-blocks puzzle with ghost piece, next preview, levels & high score.",
                    FileRel = nb + "blocks.arc", DestSub = "roms\\native\\blocks.arc",
                    CoverRel = "covers/native/blocks.png", CoverDest = "covers\\native\\blocks.png"
                },
                new StoreItem {
                    Id = "snake", Title = "Snake", Category = "ports", Badge = "PORT · " + dev.Arch.ToUpper(), Size = isMips ? "15 KB" : "27–66 KB",
                    Desc = "Classic arcade Snake compiled in pure C. Press X to toggle wrap or wall mode.",
                    FileRel = nb + "snake.arc", DestSub = "roms\\native\\snake.arc",
                    CoverRel = "covers/native/snake.png", CoverDest = "covers\\native\\snake.png"
                },
                new StoreItem {
                    Id = "breaker", Title = "Brick Breaker", Category = "ports", Badge = "PORT · " + dev.Arch.ToUpper(), Size = isMips ? "12 KB" : "26–63 KB",
                    Desc = "Multi-stage brick-breaker with paddle angle physics and saved high score.",
                    FileRel = nb + "breaker.arc", DestSub = "roms\\native\\breaker.arc",
                    CoverRel = "covers/native/breaker.png", CoverDest = "covers\\native\\breaker.png"
                },
                new StoreItem {
                    Id = "skyhop", Title = "Sky Hop", Category = "ports", Badge = "PORT · " + dev.Arch.ToUpper(), Size = isMips ? "12 KB" : "44–66 KB",
                    Desc = "One-button Flappy-style native arcade jumper tuned for " + dev.RamMb + " MB RAM.",
                    FileRel = nb + "skyhop.arc", DestSub = "roms\\native\\skyhop.arc",
                    CoverRel = "covers/native/skyhop.png", CoverDest = "covers\\native\\skyhop.png"
                },
                new StoreItem {
                    Id = "mines", Title = "Minesweeper", Category = "ports", Badge = "PORT · " + dev.Arch.ToUpper(), Size = isMips ? "12 KB" : "33–64 KB",
                    Desc = "Clean 10x8 Minesweeper sized for 640x480. A reveals, X flags mines.",
                    FileRel = nb + "mines.arc", DestSub = "roms\\native\\mines.arc",
                    CoverRel = "covers/native/mines.png", CoverDest = "covers\\native\\mines.png"
                },
                // Additional 4 native ports available on A33 & RK3326 builds
                new StoreItem {
                    Id = "hilldrive", Title = "Hill Drive", Category = "ports", Badge = "PORT · " + dev.Arch.ToUpper(), Size = "51–100 KB",
                    Desc = "Physics-based hill-climbing racer compiled in pure C for 640x480.",
                    FileRel = nb + "hilldrive.arc", DestSub = "roms\\native\\hilldrive.arc", TargetArch = (isMips ? "arm-only" : dev.Arch)
                },
                new StoreItem {
                    Id = "jetpack", Title = "Jetpack", Category = "ports", Badge = "PORT · " + dev.Arch.ToUpper(), Size = "94–110 KB",
                    Desc = "Side-scrolling jetpack arcade runner compiled in pure C.",
                    FileRel = nb + "jetpack.arc", DestSub = "roms\\native\\jetpack.arc", TargetArch = (isMips ? "arm-only" : dev.Arch)
                },
                new StoreItem {
                    Id = "skybounce", Title = "Sky Bounce", Category = "ports", Badge = "PORT · " + dev.Arch.ToUpper(), Size = "43–69 KB",
                    Desc = "Vertical platform jumper tuned for 640x480 D-pad play.",
                    FileRel = nb + "skybounce.arc", DestSub = "roms\\native\\skybounce.arc", TargetArch = (isMips ? "arm-only" : dev.Arch)
                },
                new StoreItem {
                    Id = "slither", Title = "Slither", Category = "ports", Badge = "PORT · " + dev.Arch.ToUpper(), Size = "45–77 KB",
                    Desc = "Arena serpent game compiled in pure C with smooth framebuffer rendering.",
                    FileRel = nb + "slither.arc", DestSub = "roms\\native\\slither.arc", TargetArch = (isMips ? "arm-only" : dev.Arch)
                },

                // ==================== EMULATORS (HiChip E3100 Built-in) ====================
                new StoreItem { Id = "bi-nes",  Title = "NES / Famicom (FCEUmm)",       Category = "emulators", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Built into Arcadia OS v2.1.5. Drop .nes/.zip ROMs into roms\\nes\\.", BuiltIn = true, TargetArch = "mipsel" },
                new StoreItem { Id = "bi-snes", Title = "SNES / Super Famicom",         Category = "emulators", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Built into Arcadia OS v2.1.5. Drop .sfc/.smc/.zip ROMs into roms\\snes\\.", BuiltIn = true, TargetArch = "mipsel" },
                new StoreItem { Id = "bi-gb",   Title = "Game Boy / Color (Gambatte)",  Category = "emulators", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Built into Arcadia OS v2.1.5. Drop .gb/.gbc ROMs into roms\\gb\\ or gbc\\.", BuiltIn = true, TargetArch = "mipsel" },
                new StoreItem { Id = "bi-gba",  Title = "Game Boy Advance (mGBA)",      Category = "emulators", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Built into Arcadia OS v2.1.5. Drop .gba/.zip ROMs into roms\\gba\\.", BuiltIn = true, TargetArch = "mipsel" },
                new StoreItem { Id = "bi-md",   Title = "Mega Drive / Genesis",         Category = "emulators", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Built into Arcadia OS v2.1.5 (Genesis Plus GX). Drop ROMs into roms\\megadrive\\.", BuiltIn = true, TargetArch = "mipsel" },
                new StoreItem { Id = "bi-sms",  Title = "Master System & Game Gear",    Category = "emulators", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Built into Arcadia OS v2.1.5 (Genesis Plus GX). Use roms\\mastersystem\\ or gamegear\\.", BuiltIn = true, TargetArch = "mipsel" },
                new StoreItem { Id = "bi-psx",  Title = "PlayStation 1 (nzeus-pcsx)",   Category = "emulators", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Built into Arcadia OS v2.1.5 (selected games). Use .cue+.bin/.chd/.pbp in roms\\psx\\.", BuiltIn = true, TargetArch = "mipsel" },

                // ==================== EMULATORS (HiChip E3100 Downloadable) ====================
                new StoreItem {
                    Id = "core-pce", Title = "PC Engine / TurboGrafx-16", Category = "emulators", Badge = "MIPS CORE", Size = "2.5 MB",
                    Desc = "Prebuilt HiChip MIPS core (mednafen_pce_fast). Drop .pce/.chd into roms\\pcengine\\.",
                    FileRel = "cores/mednafen_pce_fast_libretro.so", DestSub = "cores\\retro-mednafen-pce-fast\\mednafen_pce_fast_libretro.so",
                    MipsOnly = true, TargetArch = "mipsel"
                },
                new StoreItem {
                    Id = "core-a2600", Title = "Atari 2600 (Stella 2014)", Category = "emulators", Badge = "MIPS CORE", Size = "1.7 MB",
                    Desc = "Prebuilt HiChip MIPS core (stella2014). Drop .a26/.bin into roms\\atari2600\\.",
                    FileRel = "cores/stella2014_libretro.so", DestSub = "cores\\retro-stella2014\\stella2014_libretro.so",
                    MipsOnly = true, TargetArch = "mipsel"
                },
                new StoreItem {
                    Id = "core-a7800", Title = "Atari 7800 (ProSystem)", Category = "emulators", Badge = "MIPS CORE", Size = "186 KB",
                    Desc = "Prebuilt HiChip MIPS core (prosystem). Drop .a78/.bin into roms\\atari7800\\.",
                    FileRel = "cores/prosystem_libretro.so", DestSub = "cores\\retro-prosystem\\prosystem_libretro.so",
                    MipsOnly = true, TargetArch = "mipsel"
                },
                new StoreItem {
                    Id = "core-ws", Title = "WonderSwan / Color", Category = "emulators", Badge = "MIPS CORE", Size = "655 KB",
                    Desc = "Prebuilt HiChip MIPS core (mednafen_wswan). Drop .ws/.wsc into roms\\wonderswan\\.",
                    FileRel = "cores/mednafen_wswan_libretro.so", DestSub = "cores\\retro-mednafen-wswan\\mednafen_wswan_libretro.so",
                    MipsOnly = true, TargetArch = "mipsel"
                },
                new StoreItem {
                    Id = "core-fake08", Title = "PICO-8 Fantasy Console (FAKE-08)", Category = "emulators", Badge = "FANTASY", Size = "966 KB",
                    Desc = "Prebuilt HiChip MIPS core (fake08) for .p8/.p8.png carts in roms\\pico8\\.",
                    FileRel = "cores/fake08_libretro.so", DestSub = "cores\\retro-fake08\\fake08_libretro.so",
                    MipsOnly = true, TargetArch = "mipsel"
                },

                // ==================== EMULATORS (Pinned cores-v1: RK3326 aarch64 & A33 armhf) ====================
                new StoreItem { Id = "aarch64-stella2014", Title = "Atari 2600 (Stella 2014)", Category = "emulators", Badge = "ATARI", Size = "523 KB", Desc = "Classic Atari 2600 (.a26/.bin) in roms\\atari2600\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-stella2014_libretro.so.zip", ExpectedSha256 = "74e9dcc338117dde9cd5d29915584e69334d3cee73d283d4133037d2f709e5d2", IsZipCore = true, DestSub = "cores\\retro-stella2014\\stella2014_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-prosystem", Title = "Atari 7800 (ProSystem)", Category = "emulators", Badge = "ATARI", Size = "57 KB", Desc = "Atari 7800 (.a78/.bin) in roms\\atari7800\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-prosystem_libretro.so.zip", ExpectedSha256 = "5904f5ef8957a18cc117545842a70e7f65bed95a9ba120bfcc3f02e3c22052ce", IsZipCore = true, DestSub = "cores\\retro-prosystem\\prosystem_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-mednafen_pce_fast", Title = "PC Engine / TurboGrafx-16", Category = "emulators", Badge = "PCE", Size = "599 KB", Desc = "NEC PC Engine / TG-16 (.pce/.chd/.cue) in roms\\pcengine\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-mednafen_pce_fast_libretro.so.zip", ExpectedSha256 = "5646e843f8bf3f60e76396a014e7a9d39bc3c9b3c6deb2ea53fdd21ff025aa3a", IsZipCore = true, DestSub = "cores\\retro-mednafen-pce-fast\\mednafen_pce_fast_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-mednafen_wswan", Title = "WonderSwan / Color", Category = "emulators", Badge = "WSWAN", Size = "128 KB", Desc = "Bandai WonderSwan & Color (.ws/.wsc) in roms\\wonderswan\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-mednafen_wswan_libretro.so.zip", ExpectedSha256 = "6fcf505256c897fed5832243646f2629dad3b8edc014519bb1131f8ef975ed9b", IsZipCore = true, DestSub = "cores\\retro-mednafen-wswan\\mednafen_wswan_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-mgba", Title = "Game Boy Advance (mGBA)", Category = "emulators", Badge = "GBA", Size = "512 KB", Desc = "Fast, accurate GBA (.gba/.zip) in roms\\gba\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-mgba_libretro.so.zip", ExpectedSha256 = "974df10d8a939658e9c649b1e75d1c0c28e9f53bdf1d5a2a6e4e63a9925ca84f", IsZipCore = true, DestSub = "cores\\retro-mgba\\mgba_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-gambatte", Title = "Game Boy / Color (Gambatte)", Category = "emulators", Badge = "GB/GBC", Size = "520 KB", Desc = "Accurate GB & GBC (.gb/.gbc/.zip) in roms\\gb\\ or gbc\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-gambatte_libretro.so.zip", ExpectedSha256 = "2d2679fa6a587f5acf8105de0e2aa0ae264e0df096635e59839133010dab8dac", IsZipCore = true, DestSub = "cores\\retro-gambatte\\gambatte_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-fceumm", Title = "NES / Famicom (FCEUmm)", Category = "emulators", Badge = "NES", Size = "850 KB", Desc = "Nintendo NES/Famicom (.nes/.fds/.zip) in roms\\nes\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-fceumm_libretro.so.zip", ExpectedSha256 = "d4c1195fd39d7e218c592e0af003265cbf1e7c65bd7977f1ff89dbd53de74f10", IsZipCore = true, DestSub = "cores\\retro-fceumm\\fceumm_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-snes9x", Title = "SNES / Super Famicom (Snes9x)", Category = "emulators", Badge = "SNES", Size = "971 KB", Desc = "Accurate SNES core (.smc/.sfc/.zip) in roms\\snes\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-snes9x_libretro.so.zip", ExpectedSha256 = "ac91b66ed03f334305e9a79c8e64a7a7a83322b3a8033be51be1222319356a3e", IsZipCore = true, DestSub = "cores\\retro-snes9x\\snes9x_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-snes9x2010", Title = "SNES Fast (Snes9x 2010)", Category = "emulators", Badge = "SNES", Size = "728 KB", Desc = "Lighter SNES core for lower frame-time overhead. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-snes9x2010_libretro.so.zip", ExpectedSha256 = "c34ad9c9791f3b4cc8207ea7ec622f221b10c1d46e9ef76a426114ba981493a7", IsZipCore = true, DestSub = "cores\\retro-snes9x2010\\snes9x2010_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-genesis_plus_gx", Title = "Genesis / SMS / Game Gear", Category = "emulators", Badge = "SEGA", Size = "1.2 MB", Desc = "MD/Genesis, Master System, Game Gear & Sega CD. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-genesis_plus_gx_libretro.so.zip", ExpectedSha256 = "ebd738df468a6fc63738941a2f10b182e3c08e3bf8a3a4ce242d6dffbd730d86", IsZipCore = true, DestSub = "cores\\retro-genesis-plus-gx\\genesis_plus_gx_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-picodrive", Title = "Mega Drive / 32X (PicoDrive)", Category = "emulators", Badge = "SEGA", Size = "794 KB", Desc = "Fast Sega MD/CD & 32X (.32x/.md/.bin) in roms\\sega32x\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-picodrive_libretro.so.zip", ExpectedSha256 = "1b7132bf766ef0e3807642dc1286c414d8eacffb7def40d184b4180cdc5fa753", IsZipCore = true, DestSub = "cores\\retro-picodrive\\picodrive_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-fbneo", Title = "Arcade (FinalBurn Neo)", Category = "emulators", Badge = "ARCADE", Size = "22.0 MB", Desc = "Arcade & Neo Geo (.zip) in roms\\arcade\\ or neogeo\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-fbneo_libretro.so.zip", ExpectedSha256 = "782c75e9760b8e730ab4a4707dc93bb7b85be6ad13d73835f4d5c3c09a3440a9", IsZipCore = true, DestSub = "cores\\retro-fbneo\\fbneo_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-pcsx_rearmed", Title = "PlayStation 1 (PCSX ReARMed)", Category = "emulators", Badge = "PS1", Size = "595 KB", Desc = "PS1 (.cue+.bin/.chd/.pbp) in roms\\psx\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-pcsx_rearmed_libretro.so.zip", ExpectedSha256 = "eda9a536e30f1503b28cd524593d3e7076cf224a25813c46f50670ed6d58d419", IsZipCore = true, DestSub = "cores\\retro-pcsx-rearmed\\pcsx_rearmed_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-mupen64plus_next", Title = "Nintendo 64 (Mupen64Plus-Next)", Category = "emulators", Badge = "N64", Size = "2.5 MB", Desc = "N64 (.n64/.z64/.v64) in roms\\n64\\. Best on RK3326. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-mupen64plus_next_libretro.so.zip", ExpectedSha256 = "25150e3b9eef7712a21cac0d2c433d3dd68b78138302c6e2693bb9282c23a9a6", IsZipCore = true, DestSub = "cores\\retro-mupen64plus-next\\mupen64plus_next_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-parallel_n64", Title = "Nintendo 64 (ParaLLEl N64)", Category = "emulators", Badge = "N64", Size = "3.7 MB", Desc = "Alternative N64 core for RK3326 compatibility. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-parallel_n64_libretro.so.zip", ExpectedSha256 = "dcb32a2c1e6fa346a955e4cb913d89ed6308fc57887866e1cdb246de98ab09d3", IsZipCore = true, DestSub = "cores\\retro-parallel-n64\\parallel_n64_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-flycast", Title = "Dreamcast / Naomi (Flycast)", Category = "emulators", Badge = "DC", Size = "6.8 MB", Desc = "Sega Dreamcast (.chd/.cdi/.gdi) in roms\\dreamcast\\. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-flycast_libretro.so.zip", ExpectedSha256 = "8b7532a741b7511b429a7630591652cad385399dbfbe74a703774b5677afdd47", IsZipCore = true, DestSub = "cores\\retro-flycast\\flycast_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-desmume", Title = "Nintendo DS (DeSmuME)", Category = "emulators", Badge = "NDS", Size = "985 KB", Desc = "Nintendo DS (.nds) in roms\\nds\\. Slower than melonDS. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-desmume_libretro.so.zip", ExpectedSha256 = "bd65c0edb1a5faf1938ee67fbeee0fe54807787edce2f878899a7b737b31de3c", IsZipCore = true, DestSub = "cores\\retro-desmume\\desmume_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-melonds", Title = "Nintendo DS (melonDS)", Category = "emulators", Badge = "NDS", Size = "790 KB", Desc = "Fast Nintendo DS (.nds) in roms\\nds\\. Best on RK3326. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-melonds_libretro.so.zip", ExpectedSha256 = "dd0fd50b08f0e5dc3d8023c9f9efa5fb84c99ada60a89bc51235bf8138742560", IsZipCore = true, DestSub = "cores\\retro-melonds\\melonds_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "aarch64-ppsspp", Title = "PlayStation Portable (PPSSPP)", Category = "emulators", Badge = "PSP", Size = "8.5 MB", Desc = "PSP (.iso/.cso/.chd) in roms\\psp\\. 1x res recommended. Pinned cores-v1 (SHA-256 verified).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/aarch64-ppsspp_libretro.so.zip", ExpectedSha256 = "8e6309c25d98378d9297db20baaf82dd88f39e15ed6cb276431369432698a867", IsZipCore = true, DestSub = "cores\\retro-ppsspp\\ppsspp_libretro.so", TargetArch = "aarch64" },
                new StoreItem { Id = "armhf-stella2014", Title = "Atari 2600 (Stella 2014)", Category = "emulators", Badge = "ATARI", Size = "397 KB", Desc = "Classic Atari 2600 (.a26/.bin) in roms\\atari2600\\. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-stella2014_libretro.so.zip", ExpectedSha256 = "3e7f1fcce44ee7c8fab9488b8564ed18cfa62a3870f488001762cdcfabce451c", IsZipCore = true, DestSub = "cores\\retro-stella2014\\stella2014_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-prosystem", Title = "Atari 7800 (ProSystem)", Category = "emulators", Badge = "ATARI", Size = "26 KB", Desc = "Atari 7800 (.a78/.bin) in roms\\atari7800\\. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-prosystem_libretro.so.zip", ExpectedSha256 = "7a6d1a61bd23702bc0a670192df140504b0ebe528ffe35c9d6279e7af88b978e", IsZipCore = true, DestSub = "cores\\retro-prosystem\\prosystem_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-mednafen_pce_fast", Title = "PC Engine / TurboGrafx-16", Category = "emulators", Badge = "PCE", Size = "370 KB", Desc = "NEC PC Engine / TG-16 (.pce/.chd/.cue) in roms\\pcengine\\. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-mednafen_pce_fast_libretro.so.zip", ExpectedSha256 = "22aa3b4997e073bfc9ebe591999327f49f23a328c2201fab806ff0a8cfbb4495", IsZipCore = true, DestSub = "cores\\retro-mednafen-pce-fast\\mednafen_pce_fast_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-mednafen_wswan", Title = "WonderSwan / Color", Category = "emulators", Badge = "WSWAN", Size = "73 KB", Desc = "Bandai WonderSwan & Color (.ws/.wsc) in roms\\wonderswan\\. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-mednafen_wswan_libretro.so.zip", ExpectedSha256 = "6bfc7ebd8cc4f66a74e1cabd6c95cc3c958e078be739935d833a19ae3a8ed2a2", IsZipCore = true, DestSub = "cores\\retro-mednafen-wswan\\mednafen_wswan_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-mgba", Title = "Game Boy Advance (mGBA)", Category = "emulators", Badge = "GBA", Size = "272 KB", Desc = "Fast, accurate GBA (.gba/.zip) in roms\\gba\\. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-mgba_libretro.so.zip", ExpectedSha256 = "a19b0c005133e606dcc8505f390cdc0503a4154ea97faffc4bad2736af761018", IsZipCore = true, DestSub = "cores\\retro-mgba\\mgba_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-gambatte", Title = "Game Boy / Color (Gambatte)", Category = "emulators", Badge = "GB/GBC", Size = "101 KB", Desc = "Accurate GB & GBC (.gb/.gbc/.zip) in roms\\gb\\ or gbc\\. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-gambatte_libretro.so.zip", ExpectedSha256 = "aad24eb223a3a54d32d85dade6cfb524ba4cbec0524582518feb472f7688bcc9", IsZipCore = true, DestSub = "cores\\retro-gambatte\\gambatte_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-fceumm", Title = "NES / Famicom (FCEUmm)", Category = "emulators", Badge = "NES", Size = "235 KB", Desc = "Nintendo NES/Famicom (.nes/.fds/.zip) in roms\\nes\\. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-fceumm_libretro.so.zip", ExpectedSha256 = "281ae31526d34cbacd3bcb4de93386dc4119f33abca03a2a8bf1f78fb317899f", IsZipCore = true, DestSub = "cores\\retro-fceumm\\fceumm_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-snes9x", Title = "SNES / Super Famicom (Snes9x)", Category = "emulators", Badge = "SNES", Size = "513 KB", Desc = "Accurate SNES core (.smc/.sfc/.zip) in roms\\snes\\. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-snes9x_libretro.so.zip", ExpectedSha256 = "13d287fdfd8ebf947dc86f5305e17decb30ae207e889029fa614a8f944b69aa6", IsZipCore = true, DestSub = "cores\\retro-snes9x\\snes9x_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-snes9x2010", Title = "SNES Fast (Snes9x 2010)", Category = "emulators", Badge = "SNES", Size = "630 KB", Desc = "Lighter SNES core for lower frame-time overhead. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-snes9x2010_libretro.so.zip", ExpectedSha256 = "60c0f13ecf01516c43c41aad57744a0272a797e7e5f41cd4bdc5294ac17627b3", IsZipCore = true, DestSub = "cores\\retro-snes9x2010\\snes9x2010_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-genesis_plus_gx", Title = "Genesis / SMS / Game Gear", Category = "emulators", Badge = "SEGA", Size = "680 KB", Desc = "MD/Genesis, Master System, Game Gear & Sega CD. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-genesis_plus_gx_libretro.so.zip", ExpectedSha256 = "618027cdda7430613f3ed95ceb280909cade4c213369444ff38a36511bf957a8", IsZipCore = true, DestSub = "cores\\retro-genesis-plus-gx\\genesis_plus_gx_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-picodrive", Title = "Mega Drive / 32X (PicoDrive)", Category = "emulators", Badge = "SEGA", Size = "397 KB", Desc = "Fast Sega MD/CD & 32X (.32x/.md/.bin) in roms\\sega32x\\. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-picodrive_libretro.so.zip", ExpectedSha256 = "466f61e7e00ad2bbf3e1de043d1456384d3b9090f638e4a5d3c3afe39440c0ea", IsZipCore = true, DestSub = "cores\\retro-picodrive\\picodrive_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-fbneo", Title = "Arcade (FinalBurn Neo)", Category = "emulators", Badge = "ARCADE", Size = "8.3 MB", Desc = "Arcade & Neo Geo (.zip) in roms\\arcade\\ or neogeo\\. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-fbneo_libretro.so.zip", ExpectedSha256 = "9853030c88d611bbec9c7104a69cc5412e4e804f32331a31145034b7affb0ee0", IsZipCore = true, DestSub = "cores\\retro-fbneo\\fbneo_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-pcsx_rearmed", Title = "PlayStation 1 (PCSX ReARMed)", Category = "emulators", Badge = "PS1", Size = "524 KB", Desc = "PS1 (.cue+.bin/.chd/.pbp) in roms\\psx\\. Pinned cores-v1 (glibc; requires compatible host OS).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-v1/armhf-pcsx_rearmed_libretro.so.zip", ExpectedSha256 = "34e9da7b8b0dc6714ffbfb3e105095092d6804a2d20b55c6b1101dde9f9320b3", IsZipCore = true, DestSub = "cores\\retro-pcsx-rearmed\\pcsx_rearmed_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-parallel_n64", Title = "Nintendo 64 (ParaLLEl N64)", Category = "emulators", Badge = "N64", Size = "609 KB", Desc = "N64 (.z64/.n64/.v64) in roms\\n64\\. Experimental ARMv7 GLES2 (cores-armhf-extra-v1; glibc 2.27+ & libGLESv2.so).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-armhf-extra-v1/armhf-parallel_n64_libretro.so.zip", ExpectedSha256 = "a804e081cfc7e6366dd02239f1353edfea3ce249807007ec174cf259efd96ec9", IsZipCore = true, DestSub = "cores\\retro-parallel-n64\\parallel_n64_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-flycast", Title = "Dreamcast / Naomi (Flycast)", Category = "emulators", Badge = "DC", Size = "1.2 MB", Desc = "Dreamcast (.chd/.cdi/.gdi) in roms\\dreamcast\\. Experimental ARMv7 GLES2 (cores-armhf-extra-v1; glibc 2.28+ & libGLESv2.so).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-armhf-extra-v1/armhf-flycast_libretro.so.zip", ExpectedSha256 = "eaed201fe0740ae66da2c70fc61a87564e87fd5df1926ab4479e97b3843d9a94", IsZipCore = true, DestSub = "cores\\retro-flycast\\flycast_libretro.so", TargetArch = "armv7hf" },
                new StoreItem { Id = "armhf-ppsspp_xtreme", Title = "PSP (PPSSPP Xtreme)", Category = "emulators", Badge = "PSP", Size = "11.6 MB", Desc = "PSP (.iso/.cso/.chd) in roms\\psp\\. Experimental ARMv7 GLES2 (cores-armhf-extra-v1; libGLESv2.so; 1x res).", DownloadUrl = "https://github.com/mehuljain866/Project-Arcadia/releases/download/cores-armhf-extra-v1/armhf-ppsspp_xtreme_libretro.so.zip", ExpectedSha256 = "4a62d59d6f42464be6e116259ee3060e86b81bc16ea0f050c00e36b497121d5a", IsZipCore = true, DestSub = "cores\\retro-ppsspp\\ppsspp_xtreme_libretro.so", TargetArch = "armv7hf" },

                // ==================== APPS (Downloadable) ====================
                new StoreItem {
                    Id = "core-nano-j2me", Title = "Java ME (nano_j2me · " + dev.J2meEngine + ")", Category = "apps", Badge = "RUNTIME", Size = "2.9–3.7 MB",
                    Desc = "Runs classic .jar/.jad games (CLDC 1.1 / MIDP 2.0 / M3G 3D / Nokia). Installs " + dev.Arch + " core.",
                    FileRel = dev.J2meFileRel, DestSub = "cores\\retro-j2me\\nano_j2me_libretro.so"
                },
                new StoreItem {
                    Id = "java-demo", Title = "Arcadia J2ME Demo MIDlet", Category = "apps", Badge = "JAVA DEMO", Size = "2 KB",
                    Desc = "Tiny homebrew .jar test MIDlet for verifying the J2ME core and controls on any console.",
                    FileRel = "j2me/ArcadiaDemo.jar", DestSub = "roms\\java\\ArcadiaDemo.jar"
                },
                new StoreItem {
                    Id = "java-standalone", Title = "arcadia-j2me Standalone (MIPS)", Category = "apps", Badge = "MIPS ONLY", Size = "78 KB",
                    Desc = "Lightweight HiChip standalone J2ME runner with SELECT touch cursor mode.",
                    FileRel = "j2me/arcadia-j2me", DestSub = "cores\\retro-j2me\\arcadia-j2me",
                    MipsOnly = true, TargetArch = "mipsel"
                },
                new StoreItem {
                    Id = "tool-moonlight",
                    Title = dev.Arch == "mipsel"
                        ? "Moonlight Helper (360p@30 · Untested)"
                        : (dev.Arch == "aarch64" ? "Moonlight Helper (480p@60 VPU)" : "Moonlight Helper (480p@30)"),
                    Category = "apps",
                    Badge = dev.Arch == "aarch64" ? "STREAMING" : "EXPERIMENTAL",
                    Size = "3 KB",
                    Desc = dev.Arch == "mipsel"
                        ? "Purely experimental, untested 640x360 @ 30 fps (1000 kbps) launcher script. Requires moonlight-embedded + USB Wi-Fi. For wired PC streaming, use PC 2nd Screen (:7474)."
                        : (dev.Arch == "aarch64"
                            ? "640x480 @ 60 fps H.264 launcher preferring Rockchip VPU decode (-platform rk). Requires moonlight-embedded/qt on your base OS."
                            : "640x480 @ 30 fps H.264 launcher (software FFmpeg decode; no mainline A33 Cedar VPU backend). Requires moonlight-embedded on your base OS."),
                    FileRel = (string.IsNullOrEmpty(dev.OverlayPortDir) ? "ports/r36s-rk3326" : dev.OverlayPortDir) + "/arcadia-moonlight.sh",
                    DestSub = "bin\\arcadia-moonlight.sh",
                    InfoOnly = string.IsNullOrEmpty(dev.OverlayPortDir)
                },

                // ==================== APPS (Built-in) ====================
                new StoreItem { Id = "app-media",   Title = "Media Player (Video & Music)", Category = "apps", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Pre-installed video & iPod-style music player (.lrc lyrics, album art, speaker toggle).", BuiltIn = true },
                new StoreItem { Id = "app-album",   Title = "Album & Screenshots",          Category = "apps", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Pre-installed photo gallery and PNG screenshot viewer on HOME dock.", BuiltIn = true },
                new StoreItem { Id = "app-browser", Title = "Offline Browser",              Category = "apps", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Pre-installed offline HTML/Wikipedia reader with Sepia mode and inline images.", BuiltIn = true },
                new StoreItem { Id = "app-taskmgr", Title = "Task Manager (Hold FN 3s)",    Category = "apps", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Pre-installed live CPU/RAM sparklines and process killer accessible from anywhere.", BuiltIn = true },
                new StoreItem { Id = "app-usb",     Title = "USB Pad / Deck / 2nd Screen",  Category = "apps", Badge = "BUILT-IN", Size = "PREINSTALLED", Desc = "Wired Xbox 360 XInput, Stream Deck macros, MTP file transfer, and 640x480 PC 2nd Screen.", BuiltIn = true },
                new StoreItem {
                    Id = "headroom-info", Title = "Hardware Headroom & Vulkan Guide", Category = "apps", Badge = dev.RamMb + " MB", Size = "INFO",
                    Desc = "Active: " + dev.Name + "\r\nMax recommended: " + dev.MaxSystem + "\r\nGPU: " + dev.Gpu + "\r\n\r\n" +
                           (dev.Vulkan ? "Tip: On RK3326, experimental Vulkan works on kernel 5.10 + libmali g29p1. Use arcadia-perf-tune.sh game for N64/PSP/DC frame pacing."
                                       : "Note: This GPU/SoC has no hardware Vulkan. Use native C / JIT J2ME / LZ4 zram for best frame times."),
                    InfoOnly = true
                },
            };
            _storeItems = list;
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
                Text = "Portable R36S V2.7 installer, safe updater, game & core store, card manager & manual",
                Font = new Font("Segoe UI", 9.2f, FontStyle.Bold),
                Location = new Point(24, 50),
                AutoSize = true,
                UseMnemonic = false
            };

            _btnTheme = new NeoButton { Text = "DARK MODE", Size = new Size(124, 42), Dock = DockStyle.Fill };
            _btnTheme.Click += (s, e) => { _th = _th.Dark ? NeoTheme.Light() : NeoTheme.DarkMode(); ApplyTheme(); };

            Panel themeWrap = new Panel { Dock = DockStyle.Right, Width = 152, Padding = new Padding(8, 22, 20, 22), BackColor = Color.Transparent };
            themeWrap.Controls.Add(_btnTheme);

            _headerPanel.Controls.Add(_titleLabel);
            _headerPanel.Controls.Add(_subLabel);
            _headerPanel.Controls.Add(themeWrap);

            _statusStrip = new Panel { Dock = DockStyle.Top, Height = 56, Padding = new Padding(18, 8, 18, 4) };
            Font tabFont = new Font("Segoe UI", 8.0f, FontStyle.Bold);
            int tx = 20, tGap = 7, tH = 38, tW = 81;
            Func<string, NeoButton> mkTab = (label) =>
            {
                NeoButton b = new NeoButton { Text = label, Size = new Size(tW, tH), Location = new Point(tx, 10), Font = tabFont };
                tx += tW + tGap;
                return b;
            };
            NeoButton t0 = mkTab("ACTIONS");
            NeoButton t1 = mkTab("STORE");
            NeoButton t2 = mkTab("SAVES");
            NeoButton t3 = mkTab("SCREEN");
            NeoButton t4 = mkTab("TOOLS");
            NeoButton t5 = mkTab("DECK");
            NeoButton t6 = mkTab("CINEMA");
            NeoButton t7 = mkTab("WEB");
            NeoButton t8 = mkTab("GUIDE");
            NeoButton t9 = mkTab("ABOUT");
            NeoButton t10 = mkTab("N64 LAB");
            t0.Click += (s, e) => SwitchTab(0);
            t1.Click += (s, e) => { SwitchTab(1); DetectTargetAsync(); };
            t2.Click += (s, e) => { SwitchTab(2); RefreshSavesAsync(); };
            t3.Click += (s, e) => { SwitchTab(3); if (string.IsNullOrWhiteSpace(_scrIpBox.Text)) DetectConsoleUsbIpAsync(); };
            t4.Click += (s, e) => { SwitchTab(4); DetectFfmpeg(); DetectTargetAsync(); };
            t5.Click += (s, e) => { SwitchTab(5); DetectTargetAsync(); LoadDeckIniFromDevice(); };
            t6.Click += (s, e) => { SwitchTab(6); DetectFfmpeg(); DetectYtDlp(); DetectTargetAsync(); RefreshCinemaQueue(); };
            t7.Click += (s, e) => { SwitchTab(7); DetectTargetAsync(); RefreshWebSavedList(); };
            t8.Click += (s, e) => SwitchTab(8);
            t9.Click += (s, e) => SwitchTab(9);
            t10.Click += (s, e) => { SwitchTab(10); RefreshN64DeviceBanner(); };
            _tabBtns = new[] { t0, t1, t2, t3, t4, t5, t6, t7, t8, t9, t10 };

            _statusStrip.Controls.AddRange(new Control[] { t0, t1, t2, t3, t4, t5, t6, t7, t8, t9, t10 });

            Panel host = new Panel { Dock = DockStyle.Fill, Padding = new Padding(16, 4, 16, 14) };
            _pageActions = BuildActionsPage();
            _pageStore = BuildStorePage();
            _pageSaves = BuildSavesPage();
            _pageScreen = BuildScreenPage();
            _pageTools = BuildToolsPage();
            _pageDeck = BuildDeckPage();
            _pageCinema = BuildCinemaPage();
            _pageWeb = BuildWebPage();
            _pageGuide = BuildGuidePage();
            _pageAbout = BuildAboutPage();
            _pageN64 = BuildN64LabPage();
            host.Controls.Add(_pageActions);
            host.Controls.Add(_pageStore);
            host.Controls.Add(_pageSaves);
            host.Controls.Add(_pageScreen);
            host.Controls.Add(_pageTools);
            host.Controls.Add(_pageDeck);
            host.Controls.Add(_pageCinema);
            host.Controls.Add(_pageWeb);
            host.Controls.Add(_pageGuide);
            host.Controls.Add(_pageAbout);
            host.Controls.Add(_pageN64);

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

            var bUpdate = MakeBtn("Update OS (Keep Data)", "OS upgrade / overlay for selected device", () => RunDeviceOsAction("update"));
            var bInstall = MakeBtn("Install / Reinstall OS", "Full install or safe overlay for selected device", () => RunDeviceOsAction("install"));
            var bNewCard = MakeBtn("New Blank SD Card", "Set up an empty microSD card", () => RunDeviceOsAction("new"));
            var bRestore = MakeBtn("Restore Stock OS", "Revert card back to original system", () => RunScriptAsync("uninstall.ps1", true, true));
            AddButtons(_cardOs, bUpdate, bInstall, bNewCard, bRestore);

            var bOpen = MakeBtn("Open Card (Mount)", "Unlock & open SD in File Explorer", () => {
                if (ActiveDevice().Id.Contains("a33")) RunTfgptCardAsync("open");
                else RunScriptAsync("open-card.ps1", true, true);
            });
            var bClose = MakeBtn("Close Card + Covers", "Fetch box art & lock safely", () => {
                if (ActiveDevice().Id.Contains("a33")) RunTfgptCardAsync("close");
                else RunScriptAsync("close-card.ps1", true, true);
            });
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
            _logProgPanel = new Panel { Dock = DockStyle.Bottom, Height = 26, Padding = new Padding(0, 6, 0, 0), Visible = false };
            _logProgBar = new ProgressBar { Dock = DockStyle.Fill, Minimum = 0, Maximum = 100, Value = 0, Style = ProgressBarStyle.Continuous };
            _logProgLbl = new Label
            {
                Dock = DockStyle.Right,
                Width = 310,
                Padding = new Padding(10, 0, 0, 0),
                TextAlign = ContentAlignment.MiddleRight,
                Font = new Font("Segoe UI", 8.0f, FontStyle.Bold),
                Text = "Idle"
            };
            _logProgPanel.Controls.Add(_logProgBar);
            _logProgPanel.Controls.Add(_logProgLbl);
            _cardLog.Controls.Add(_logProgPanel);

            // Live App + OS Update Banner (works WITHOUT plugging in the SD card!)
            _updBanner = new Panel { Dock = DockStyle.Top, Height = 50, Padding = new Padding(6, 6, 6, 2) };
            _btnCheckUpd = new NeoButton { Text = "CHECK UPDATES", Size = new Size(134, 34), Dock = DockStyle.Fill, Font = new Font("Segoe UI", 8.0f, FontStyle.Bold) };
            _btnCheckUpd.Click += (s, e) => CheckUpdatesAsync(true);
            _btnUpdateApp = new NeoButton { Text = "UPDATE APP", Size = new Size(124, 34), Dock = DockStyle.Fill, Font = new Font("Segoe UI", 8.0f, FontStyle.Bold) };
            _btnUpdateApp.Click += (s, e) => SelfUpdateAppAsync();
            Panel chkWrap = new Panel { Dock = DockStyle.Right, Width = 142, Padding = new Padding(4, 2, 4, 6) };
            chkWrap.Controls.Add(_btnCheckUpd);
            Panel updWrap = new Panel { Dock = DockStyle.Right, Width = 132, Padding = new Padding(4, 2, 4, 6) };
            updWrap.Controls.Add(_btnUpdateApp);
            _updBannerLbl = new Label
            {
                Dock = DockStyle.Fill,
                Padding = new Padding(6, 0, 6, 0),
                TextAlign = ContentAlignment.MiddleLeft,
                Font = new Font("Segoe UI", 8.6f, FontStyle.Bold),
                Text = "App v" + GetCurrentAppVersionString() + "  |  Click [CHECK UPDATES] to check App & OS firmware (no SD needed).",
                UseMnemonic = false
            };
            _updBanner.Controls.Add(_updBannerLbl);
            _updBanner.Controls.Add(chkWrap);
            _updBanner.Controls.Add(updWrap);

            // Unified Hardware / SoC Configuration Selector
            InitDeviceProfiles();
            _devBar = new Panel { Dock = DockStyle.Top, Height = 54, Padding = new Padding(6, 4, 6, 2) };
            _devTitleLbl = new Label { Text = "TARGET DEVICE:", Location = new Point(10, 6), AutoSize = true, Font = new Font("Segoe UI", 8.2f, FontStyle.Bold) };
            _devCombo = new ComboBox { Location = new Point(120, 4), Size = new Size(410, 24), DropDownStyle = ComboBoxStyle.DropDownList, Font = new Font("Segoe UI", 8.6f, FontStyle.Bold) };
            foreach (var dp in _deviceProfiles) _devCombo.Items.Add(dp.Name);
            _devCombo.SelectedIndex = _activeDevIdx;
            _devCombo.SelectedIndexChanged += (s, e) => { _activeDevIdx = _devCombo.SelectedIndex; _customRamMb = _deviceProfiles[_activeDevIdx].RamMb; _hasSavedConsoleSpec = true; OnDeviceProfileChanged(); };
            _devCfgBtn = new NeoButton { Text = "CONFIGURE CONSOLE", Size = new Size(164, 26), Location = new Point(540, 2), Font = new Font("Segoe UI", 7.8f, FontStyle.Bold), ShadowOffset = 2 };
            _devCfgBtn.Click += (s, e) => ShowConsoleSetupDialog(false);
            _devSpecLbl = new Label { Location = new Point(10, 30), Size = new Size(920, 20), Font = new Font("Consolas", 8.0f), UseMnemonic = false, Text = "" };
            _devBar.Controls.Add(_devTitleLbl);
            _devBar.Controls.Add(_devCombo);
            _devBar.Controls.Add(_devCfgBtn);
            _devBar.Controls.Add(_devSpecLbl);

            p.Controls.Add(_cardLog);
            p.Controls.Add(_updBanner);
            p.Controls.Add(grid);
            p.Controls.Add(_devBar);
            return p;
        }

        private Panel BuildStorePage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };

            Panel topBar = new Panel { Dock = DockStyle.Top, Height = 54, Padding = new Padding(2, 6, 2, 6) };
            string[] fLabels = { "ALL", "PORTS", "EMULATORS", "APPS" };
            string[] fKeys   = { "all", "ports", "emulators", "apps" };
            _filterBtns = new NeoButton[fLabels.Length];
            int fx = 2;
            for (int i = 0; i < fLabels.Length; i++)
            {
                string key = fKeys[i];
                int bw = (i == 2) ? 112 : (i == 1 ? 84 : 74);
                NeoButton fb = new NeoButton { Text = fLabels[i], Size = new Size(bw, 34), Location = new Point(fx, 8), ShadowOffset = 3 };
                fb.Font = new Font("Segoe UI", 8.4f, FontStyle.Bold);
                fb.Click += (s, e) => { _storeFilter = key; RenderStoreList(); StyleStoreFilters(); };
                _filterBtns[i] = fb;
                topBar.Controls.Add(fb);
                fx += bw + 8;
            }

            NeoButton btnRefresh = new NeoButton { Text = "REFRESH DEVICE", Size = new Size(134, 34), Dock = DockStyle.Right, ShadowOffset = 3 };
            btnRefresh.Font = new Font("Segoe UI", 8.2f, FontStyle.Bold);
            btnRefresh.Click += (s, e) => DetectTargetAsync();
            Panel refWrap = new Panel { Dock = DockStyle.Right, Width = 144, Padding = new Padding(4, 8, 4, 8) };
            refWrap.Controls.Add(btnRefresh);
            topBar.Controls.Add(refWrap);

            _storeTargetLbl = new Label { Location = new Point(fx + 6, 8), AutoSize = true, Font = new Font("Segoe UI", 8.3f, FontStyle.Bold), Text = "Target: scanning..." };
            _storeStatusLbl = new Label { Location = new Point(fx + 6, 26), AutoSize = true, Font = new Font("Segoe UI", 8.0f, FontStyle.Regular), Text = "Uninstalled items appear first. Cores pinned at cores-v1." };
            topBar.Controls.Add(_storeTargetLbl);
            topBar.Controls.Add(_storeStatusLbl);

            _storeList = new FlowLayoutPanel
            {
                Dock = DockStyle.Fill,
                AutoScroll = true,
                FlowDirection = FlowDirection.LeftToRight,
                WrapContents = true,
                Padding = new Padding(2, 6, 2, 10)
            };

            p.Controls.Add(_storeList);
            p.Controls.Add(topBar);
            RenderStoreList();
            return p;
        }

        private bool StoreItemVisibleForDevice(StoreItem item)
        {
            string arch = ActiveDevice().Arch;
            if (ActiveDevice().InstallationType == "planned" && !item.InfoOnly && !item.BuiltIn) return false;
            if (item.MipsOnly && arch != "mipsel") return false;
            if (!string.IsNullOrEmpty(item.TargetArch))
            {
                if (item.TargetArch == "arm-only") return (arch != "mipsel");
                if (item.TargetArch != arch) return false;
            }
            return true;
        }

        private void RenderStoreList()
        {
            _storeList.SuspendLayout();
            _storeList.Controls.Clear();
            _storeCards.Clear();
            _storeInstallBtns.Clear();
            _storeDescLbls.Clear();

            string[] secKeys   = { "ports", "emulators", "apps" };
            string[] secTitles = { "PORTS  —  Native C Games", "EMULATORS  —  Available & Built-In Cores", "APPS  —  Runtimes, Helpers & Pre-Installed Apps" };
            int cardW = 420;
            int headerW = Math.Max(420, _storeList.ClientSize.Width - 28);
            if (headerW < 840) headerW = 850;

            for (int sIdx = 0; sIdx < secKeys.Length; sIdx++)
            {
                string secKey = secKeys[sIdx];
                if (_storeFilter != "all" && _storeFilter != secKey) continue;

                var secItems = new List<StoreItem>();
                foreach (StoreItem item in _storeItems)
                {
                    if (item.Category != secKey) continue;
                    if (!StoreItemVisibleForDevice(item)) continue;
                    secItems.Add(item);
                }
                if (secItems.Count == 0) continue;

                // Sort: NOT installed FIRST (above), installed/built-in BELOW, info cards last
                var notInstalled = new List<StoreItem>();
                var alreadyInst  = new List<StoreItem>();
                var infoCards    = new List<StoreItem>();
                foreach (StoreItem it in secItems)
                {
                    if (it.InfoOnly) infoCards.Add(it);
                    else if (it.BuiltIn || IsItemInstalledLocal(it)) alreadyInst.Add(it);
                    else notInstalled.Add(it);
                }
                var ordered = new List<StoreItem>();
                ordered.AddRange(notInstalled);
                ordered.AddRange(alreadyInst);
                ordered.AddRange(infoCards);

                string countNote = notInstalled.Count + " available  ·  " + alreadyInst.Count + " installed";
                Label hdr = new Label
                {
                    Text = secTitles[sIdx] + "   (" + countNote + ")",
                    Size = new Size(headerW, 28),
                    Margin = new Padding(4, (sIdx == 0 ? 4 : 14), 4, 4),
                    Padding = new Padding(8, 5, 8, 4),
                    BackColor = _th.Dark ? Color.FromArgb(46, 52, 68) : Color.FromArgb(245, 238, 214),
                    ForeColor = _th.Text,
                    Font = new Font("Segoe UI", 9.0f, FontStyle.Bold),
                    UseMnemonic = false
                };
                _storeList.Controls.Add(hdr);
                _storeList.SetFlowBreak(hdr, true);

                foreach (StoreItem item in ordered)
                {
                    bool installed = item.BuiltIn || IsItemInstalledLocal(item);
                    Color tabCol = item.Category == "ports" ? _th.Lime :
                                   item.Category == "emulators" ? (installed ? _th.Mint : _th.Sky) :
                                   (item.InfoOnly ? _th.Yellow : _th.Violet);

                    NeoCard card = new NeoCard
                    {
                        Size = new Size(cardW, 114),
                        HeaderText = (installed && !item.InfoOnly ? "INSTALLED · " : "") + item.Badge + "   " + item.Title + "  (" + item.Size + ")",
                        CardFill = _th.Card,
                        BorderColor = _th.Border,
                        ShadowColor = _th.Shadow,
                        TabColor = tabCol,
                        HeaderInk = Color.FromArgb(17, 17, 17),
                        Margin = new Padding(4, 4, 10, 10)
                    };

                    Label desc = new Label
                    {
                        Text = item.Desc,
                        Location = new Point(12, 38),
                        Size = new Size(274, 58),
                        ForeColor = _th.Muted,
                        Font = new Font("Segoe UI", 8.5f, FontStyle.Regular),
                        UseMnemonic = false
                    };

                    NeoButton btn = new NeoButton
                    {
                        Text = item.InfoOnly ? "INFO" : (installed ? "INSTALLED" : "INSTALL"),
                        Size = new Size(106, 40),
                        Location = new Point(296, 48),
                        ShadowOffset = 3,
                        FillColor = item.InfoOnly ? _th.Yellow : (installed ? _th.Lime : _th.Mint),
                        InkColor = Color.FromArgb(17, 17, 17),
                        BorderColor = _th.Border,
                        ShadowColor = _th.Shadow
                    };
                    btn.Font = new Font("Segoe UI", 8.6f, FontStyle.Bold);
                    StoreItem captured = item;
                    NeoButton capturedBtn = btn;
                    btn.Click += (s, e) => InstallStoreItemAsync(captured, capturedBtn);

                    card.Controls.Add(desc);
                    card.Controls.Add(btn);
                    _storeList.Controls.Add(card);
                    _storeCards.Add(card);
                    _storeInstallBtns.Add(btn);
                    _storeDescLbls.Add(desc);
                }
            }
            _storeList.ResumeLayout();
        }

        private void StyleStoreFilters()
        {
            if (_filterBtns == null) return;
            string[] fKeys = { "all", "ports", "emulators", "apps" };
            Color[] cols   = { _th.Yellow, _th.Lime, _th.Sky, _th.Violet };
            for (int i = 0; i < _filterBtns.Length; i++)
            {
                bool active = (_storeFilter == fKeys[i]);
                _filterBtns[i].FillColor = active ? cols[i] : _th.NeutralBtn;
                _filterBtns[i].InkColor = active ? Color.FromArgb(17, 17, 17) : _th.Text;
                _filterBtns[i].BorderColor = _th.Border;
                _filterBtns[i].ShadowColor = _th.Shadow;
                _filterBtns[i].Invalidate();
            }
        }

        private bool IsItemInstalledLocal(StoreItem item)
        {
            if (item.BuiltIn) return true;
            if (item.InfoOnly || string.IsNullOrEmpty(_detectedSdRoot) || string.IsNullOrEmpty(item.DestSub)) return false;
            return File.Exists(Path.Combine(_detectedSdRoot, item.DestSub));
        }

        private void DetectTargetAsync()
        {
            Task.Run(() =>
            {
                string sd = "";
                try
                {
                    foreach (DriveInfo d in DriveInfo.GetDrives())
                    {
                        if (!d.IsReady) continue;
                        string g = Path.Combine(d.RootDirectory.FullName, "nzeus", "games");
                        if (Directory.Exists(g)) { sd = g; break; }
                    }
                }
                catch { }

                bool mtp = false;
                if (string.IsNullOrEmpty(sd))
                {
                    try
                    {
                        Type shellType = Type.GetTypeFromProgID("Shell.Application");
                        if (shellType != null)
                        {
                            dynamic shell = Activator.CreateInstance(shellType);
                            dynamic pc = shell.NameSpace(17);
                            foreach (dynamic it in pc.Items())
                            {
                                string nm = (string)it.Name;
                                if (nm != null && nm.IndexOf("Arcadia", StringComparison.OrdinalIgnoreCase) >= 0)
                                {
                                    mtp = true;
                                    break;
                                }
                            }
                        }
                    }
                    catch { }
                }

                _detectedSdRoot = sd;
                _detectedMtp = mtp;
                try
                {
                    Invoke((Action)(() =>
                    {
                        if (_storeTargetLbl != null)
                        {
                            if (!string.IsNullOrEmpty(sd))
                            {
                                _storeTargetLbl.Text = "Target: SD " + sd;
                                _storeTargetLbl.ForeColor = _th.Dark ? _th.Lime : Color.FromArgb(20, 110, 40);
                            }
                            else if (mtp)
                            {
                                _storeTargetLbl.Text = "Target: USB MTP (Arcadia OS)";
                                _storeTargetLbl.ForeColor = _th.Dark ? _th.Sky : Color.FromArgb(14, 96, 160);
                            }
                            else
                            {
                                _storeTargetLbl.Text = "Target: none detected";
                                _storeTargetLbl.ForeColor = _th.Coral;
                            }
                        }
                        if (_activeTab == 1) RenderStoreList();
                    }));
                }
                catch { }
            });
        }

        private void SetStoreStatus(string msg)
        {
            if (InvokeRequired) { Invoke((Action)(() => SetStoreStatus(msg))); return; }
            _storeStatusLbl.Text = msg;
            Log("[Store] " + msg);
        }

        private void PromptOptionalBackup(string targetLabel, Action onProceed)
        {
            var dr = MessageBox.Show(
                "Do you want to back up your SD card in its current state before installing Project Arcadia (" + targetLabel + ")?\r\n\r\n" +
                "Recommended — if anything ever goes wrong, you can restore your exact original card from the saved .img file.\r\n\r\n" +
                "• Yes: Pick a folder in Windows Explorer and save a full read-only .img backup first\r\n" +
                "• No: Skip backup and continue straight to download & install\r\n" +
                "• Cancel: Stop (nothing touched)",
                "Back Up SD Card First?",
                MessageBoxButtons.YesNoCancel,
                MessageBoxIcon.Question);

            if (dr == DialogResult.Cancel)
            {
                Log("[Backup] Cancelled by user.");
                return;
            }
            if (dr == DialogResult.No)
            {
                onProceed();
                return;
            }

            string savePath;
            using (var sfd = new SaveFileDialog())
            {
                sfd.Title = "Choose Where to Save Your SD Card Backup (.img)";
                sfd.Filter = "Raw Disk Image (*.img)|*.img|All Files (*.*)|*.*";
                sfd.FileName = "Arcadia-SD-Backup-" + DateTime.Now.ToString("yyyyMMdd-HHmm") + ".img";
                if (sfd.ShowDialog() != DialogResult.OK)
                {
                    Log("[Backup] Save location cancelled — install stopped safely.");
                    return;
                }
                savePath = sfd.FileName;
            }

            Log("[Backup] Saving read-only backup -> " + savePath);
            Task.Run(() =>
            {
                try
                {
                    string scriptDir = ResolveScriptDir("backup-card.ps1");
                    string scriptPath = Path.Combine(scriptDir, "backup-card.ps1");
                    var psi = new ProcessStartInfo
                    {
                        FileName = "powershell.exe",
                        Arguments = "-NoProfile -ExecutionPolicy Bypass -File \"" + scriptPath + "\" -OutFile \"" + savePath + "\"",
                        WorkingDirectory = scriptDir,
                        UseShellExecute = true,
                        Verb = "runas"
                    };
                    using (var p = Process.Start(psi))
                    {
                        if (p == null) throw new Exception("Could not start backup window.");
                        p.WaitForExit();
                        if (p.ExitCode != 0 || !File.Exists(savePath))
                        {
                            Log("[Backup] Did not complete (exit " + p.ExitCode + ") — install stopped so your card stays untouched.");
                            SafeUi(() => MessageBox.Show("Backup did not complete. Installation was stopped safely so your SD card was not changed.", "Backup Incomplete", MessageBoxButtons.OK, MessageBoxIcon.Warning));
                            return;
                        }
                    }
                    Log("[Backup] Verified saved -> " + savePath + " (continuing to install...)");
                    SafeUi(onProceed);
                }
                catch (System.ComponentModel.Win32Exception)
                {
                    Log("[Backup] Administrator permission declined — install stopped.");
                }
                catch (Exception ex)
                {
                    Log("[Backup] Error: " + ex.Message);
                    SafeUi(() => MessageBox.Show("Backup error:\n\n" + ex.Message + "\r\n\r\nInstallation was stopped safely.", "Backup Error", MessageBoxButtons.OK, MessageBoxIcon.Error));
                }
            });
        }

        private void DownloadLargeFile(string url, string destPath, string label)
        {
            string part = destPath + ".part";
            Directory.CreateDirectory(Path.GetDirectoryName(destPath));
            Log("[Download] " + label + " ...");
            try
            {
                var psi = new ProcessStartInfo("curl.exe", "-4 -fL --retry 5 --retry-delay 3 --connect-timeout 20 -C - -H \"User-Agent: Project-Arcadia-Manager\" -o \"" + part + "\" \"" + url + "\"")
                {
                    CreateNoWindow = true, UseShellExecute = false
                };
                using (var p = Process.Start(psi))
                {
                    if (p != null)
                    {
                        p.WaitForExit();
                        if (p.ExitCode == 0 && File.Exists(part) && new FileInfo(part).Length > 0)
                        {
                            if (File.Exists(destPath)) File.Delete(destPath);
                            File.Move(part, destPath);
                            Log("[Download] Done: " + label + " (" + (new FileInfo(destPath).Length / 1048576) + " MB)");
                            return;
                        }
                    }
                }
            }
            catch { }

            using (var wc = new WebClient())
            {
                wc.Headers.Add("User-Agent", "Project-Arcadia-Manager");
                wc.DownloadFile(url, part);
            }
            if (!File.Exists(part) || new FileInfo(part).Length == 0)
                throw new Exception("Download failed for " + label);
            if (File.Exists(destPath)) File.Delete(destPath);
            File.Move(part, destPath);
            Log("[Download] Done: " + label + " (" + (new FileInfo(destPath).Length / 1048576) + " MB)");
        }

        private void AutoDownloadAndRunHiChip(string mode)
        {
            string localRoot = _exeDir;
            string localNzRoot = Path.Combine(localRoot, "card", "nzeus", "nzroot.img");
            string localNzData = Path.Combine(localRoot, "card", "nzeus", "nzdata.img");
            if (File.Exists(localNzRoot) && File.Exists(localNzData) && File.Exists(Path.Combine(localRoot, "more", "installer", mode == "new" ? "new-card.ps1" : "install.ps1")))
            {
                RunScriptAsync(mode == "new" ? "new-card.ps1" : "install.ps1", true, true);
                return;
            }

            Task.Run(() =>
            {
                try
                {
                    string cacheDir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "ProjectArcadia", "cache", "hichip");
                    string nzDir = Path.Combine(cacheDir, "card", "nzeus");
                    Directory.CreateDirectory(nzDir);

                    string aosZip = Path.Combine(cacheDir, "Arcadia-OS.zip");
                    string osTag = !string.IsNullOrEmpty(_latestOsTag) ? _latestOsTag : "v2.1.5";
                    string expectedSha = !string.IsNullOrEmpty(_latestOsSha) ? _latestOsSha.ToLowerInvariant() : "5340410bafad556c29a01bf30c7170a6fcf3b08a1ebd77bb500ba00f0c73aad3";

                    // 1. Download & extract Arcadia-OS.zip (boot files + latest scripts)
                    DownloadLargeFile(RepoUrl + "/releases/latest/download/Arcadia-OS.zip", aosZip, "Arcadia-OS.zip");
                    Log("[Extract] Unpacking Arcadia-OS.zip...");
                    using (var z = System.IO.Compression.ZipFile.OpenRead(aosZip))
                    {
                        foreach (var entry in z.Entries)
                        {
                            if (string.IsNullOrEmpty(entry.Name)) continue;
                            string target = Path.Combine(cacheDir, entry.FullName.Replace('/', Path.DirectorySeparatorChar));
                            Directory.CreateDirectory(Path.GetDirectoryName(target));
                            System.IO.Compression.ZipFileExtensions.ExtractToFile(entry, target, true);
                        }
                    }

                    // 2. Download & decompress nzroot.img.gz if missing or checksum differs
                    string nzRoot = Path.Combine(nzDir, "nzroot.img");
                    bool needRoot = !File.Exists(nzRoot);
                    if (!needRoot && !string.IsNullOrEmpty(expectedSha))
                    {
                        Log("[Verify] Checking cached nzroot.img SHA-256...");
                        needRoot = (ComputeSha256Hex(nzRoot) != expectedSha);
                    }
                    if (needRoot)
                    {
                        string gzPath = Path.Combine(cacheDir, "nzroot.img.gz");
                        DownloadLargeFile(RepoUrl + "/releases/download/" + osTag + "/nzroot.img.gz", gzPath, "nzroot.img.gz (" + osTag + ")");
                        Log("[Extract] Decompressing nzroot.img.gz...");
                        using (var gin = File.OpenRead(gzPath))
                        using (var gzs = new System.IO.Compression.GZipStream(gin, System.IO.Compression.CompressionMode.Decompress))
                        using (var gout = File.Create(nzRoot))
                        {
                            gzs.CopyTo(gout, 4 * 1024 * 1024);
                        }
                        try { File.Delete(gzPath); } catch { }
                        string got = ComputeSha256Hex(nzRoot);
                        if (!string.IsNullOrEmpty(expectedSha) && got != expectedSha)
                            throw new Exception("nzroot.img SHA-256 mismatch!\nExpected: " + expectedSha + "\nGot: " + got);
                        Log("[Verify] nzroot.img SHA-256 OK.");
                    }

                    // 3. Download nzdata.img (v2.0, ~1 GB) if not already cached
                    string nzData = Path.Combine(nzDir, "nzdata.img");
                    if (!File.Exists(nzData) || new FileInfo(nzData).Length < 1000000000L)
                    {
                        DownloadLargeFile(RepoUrl + "/releases/download/v2.0/nzdata.img", nzData, "nzdata.img (v2.0, ~1 GB)");
                    }
                    else
                    {
                        Log("[Cache] Reusing cached nzdata.img.");
                    }

                    // 4. Launch installer elevated from the complete cache folder!
                    string scriptName = (mode == "new") ? "new-card.ps1" : "install.ps1";
                    string scriptPath = Path.Combine(cacheDir, "more", "installer", scriptName);
                    Log("[Install] Launching " + scriptName + " (Admin prompt)...");
                    var psi = new ProcessStartInfo
                    {
                        FileName = "powershell.exe",
                        Arguments = "-NoProfile -ExecutionPolicy Bypass -File \"" + scriptPath + "\"",
                        WorkingDirectory = cacheDir,
                        UseShellExecute = true,
                        Verb = "runas"
                    };
                    Process.Start(psi);
                }
                catch (System.ComponentModel.Win32Exception)
                {
                    Log("[Install] Administrator permission declined.");
                }
                catch (Exception ex)
                {
                    Log("[Install] ERROR: " + ex.Message);
                    SafeUi(() => MessageBox.Show("Could not download/prepare HiChip installer:\n\n" + ex.Message, "Install Error", MessageBoxButtons.OK, MessageBoxIcon.Error));
                }
            });
        }

        private void AutoDownloadAndRunA33()
        {
            Task.Run(() =>
            {
                try
                {
                    string cacheDir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "ProjectArcadia", "cache", "a33");
                    string zipPath = Path.Combine(cacheDir, "Project-Arcadia-A33-Overlay-v2.2.zip");
                    Directory.CreateDirectory(cacheDir);

                    DownloadLargeFile(RepoUrl + "/releases/latest/download/Project-Arcadia-A33-Overlay-v2.2.zip", zipPath, "A33 Overlay v2.2");
                    string portDir = Path.Combine(cacheDir, "r36s-a33");
                    if (Directory.Exists(portDir)) { try { Directory.Delete(portDir, true); } catch { } }
                    Log("[Extract] Unpacking A33 overlay...");
                    using (var z = System.IO.Compression.ZipFile.OpenRead(zipPath))
                    {
                        foreach (var entry in z.Entries)
                        {
                            if (string.IsNullOrEmpty(entry.Name)) continue;
                            string target = Path.Combine(cacheDir, entry.FullName.Replace('/', Path.DirectorySeparatorChar));
                            Directory.CreateDirectory(Path.GetDirectoryName(target));
                            System.IO.Compression.ZipFileExtensions.ExtractToFile(entry, target, true);
                        }
                    }

                    string ps1 = Path.Combine(portDir, "install-a33.ps1");
                    Log("[Install] Launching one-click A33 installer (supports GA36-MB & RD36_V1.2 TFGPT001, Admin prompt)...");
                    var psi = new ProcessStartInfo
                    {
                        FileName = "powershell.exe",
                        Arguments = "-NoProfile -ExecutionPolicy Bypass -File \"" + ps1 + "\"",
                        WorkingDirectory = portDir,
                        UseShellExecute = true,
                        Verb = "runas"
                    };
                    Process.Start(psi);
                }
                catch (System.ComponentModel.Win32Exception)
                {
                    Log("[Install] Administrator permission declined.");
                }
                catch (Exception ex)
                {
                    Log("[Install] ERROR: " + ex.Message);
                    SafeUi(() => MessageBox.Show("Could not download/run A33 installer:\n\n" + ex.Message, "A33 Install Error", MessageBoxButtons.OK, MessageBoxIcon.Error));
                }
            });
        }

        private void RunDeviceOsAction(string mode)
        {
            DeviceProfile d = ActiveDevice();
            if (d.IsImageOs)
            {
                if (mode == "update") RunScriptAsync("update.ps1", true, true);
                else if (mode == "install") PromptOptionalBackup("HiChip E3100", () => AutoDownloadAndRunHiChip("install"));
                else PromptOptionalBackup("HiChip E3100 — Blank SD", () => AutoDownloadAndRunHiChip("new"));
                return;
            }
            if (d.Id.Contains("a33"))
            {
                PromptOptionalBackup("Allwinner A33", () => AutoDownloadAndRunA33());
                return;
            }
            // RK3326: optional backup prompt, then download non-destructive overlay bundle
            PromptOptionalBackup(d.Name, () => DownloadOverlayBundle(d));
        }

        private void DownloadOverlayBundle(DeviceProfile d)
        {
            using (var fbd = new FolderBrowserDialog())
            {
                fbd.Description = "Choose a folder on your PC or SD card to save the " + d.Name + " Arcadia overlay bundle:";
                if (fbd.ShowDialog() != DialogResult.OK) return;
                string outDir = Path.Combine(fbd.SelectedPath, Path.GetFileName(d.OverlayPortDir));
                Log("[Overlay] Downloading " + d.Name + " overlay -> " + outDir);
                Task.Run(() =>
                {
                    try
                    {
                        var files = new List<string> {
                            "PORT.md", "console.conf", "install-overlay.sh", "arcadia-perf-tune.sh", "arcadia-bt-pad.sh",
                            "arcadia-usbpad.sh", "arcadia-usbmode.sh", "arcadia-usbmtp.sh", "arcadia-update-overlay.sh", "arcadia-moonlight.sh",
                            "bin/arcadia-home", "bin/arcadia-taskmgr", "bin/arcadia-xinput", "bin/arcadia-screen", "bin/arcadia-usbhid",
                            "bin/nano_j2me_libretro.so", "bin/nano_j2me_libretro.info", "bin/nano_j2me_LICENSE.txt"
                        };
                        if (d.Id.Contains("a33"))
                        {
                            files.Add("install-a33.bat");
                            files.Add("install-a33.ps1");
                            files.Add("Project Arcadia.sh");
                            files.Add("TfgptCard.psm1");
                            files.Add("tfgpt-card.bat");
                            files.Add("inspect-a33-img.bat");
                        }
                        if (d.NativeGames != null && d.NativeGames.Length > 0)
                        {
                            foreach (string g in d.NativeGames) files.Add("bin/native/" + g);
                        }
                        foreach (string rel in files)
                        {
                            string fullRel = d.OverlayPortDir + "/" + rel;
                            byte[] data = FetchRepoBytes(fullRel);
                            string dst = Path.Combine(outDir, rel.Replace('/', Path.DirectorySeparatorChar));
                            Directory.CreateDirectory(Path.GetDirectoryName(dst));
                            File.WriteAllBytes(dst, data);
                            Log("  + " + rel + " (" + (data.Length / 1024) + " KB)");
                        }
                        string nextHint = d.Id.Contains("a33")
                            ? "Double-click install-a33.bat inside that folder to copy everything straight onto your A33 SD card (then launch Ports -> Project Arcadia on the console!)."
                            : "Copy that folder to your " + d.Arch + " handheld and run:\r\n  sh install-overlay.sh";
                        Log("[Overlay] DONE! " + nextHint.Replace("\r\n", " "));
                        Invoke((Action)(() => MessageBox.Show(
                            "Overlay ready at:\r\n" + outDir + "\r\n\r\n" +
                            nextHint + "\r\n\r\n" +
                            "Never overwrites your bootloader, kernel, .dtb, or script.bin!",
                            "Arcadia Overlay Ready", MessageBoxButtons.OK, MessageBoxIcon.Information)));
                    }
                    catch (Exception ex)
                    {
                        Log("[Overlay] ERROR: " + ex.Message);
                    }
                });
            }
        }

        private byte[] FetchRepoBytes(string repoRelPath)
        {
            string local = Path.Combine(_exeDir, repoRelPath.Replace('/', Path.DirectorySeparatorChar));
            if (File.Exists(local)) return File.ReadAllBytes(local);
            using (WebClient wc = new WebClient())
            {
                wc.Headers.Add("User-Agent", "Project-Arcadia-Manager");
                return wc.DownloadData(RawRepoBase + repoRelPath);
            }
        }

        private byte[] FetchStoreBytes(string relPath)
        {
            if (relPath.StartsWith("ports/") || relPath.StartsWith("store/"))
                return FetchRepoBytes(relPath);
            if (relPath.StartsWith("../"))
                return FetchRepoBytes(relPath.Substring(3));
            string local = Path.Combine(_exeDir, "store", relPath.Replace('/', Path.DirectorySeparatorChar));
            if (File.Exists(local)) return File.ReadAllBytes(local);
            using (WebClient wc = new WebClient())
            {
                wc.Headers.Add("User-Agent", "Project-Arcadia-Manager");
                return wc.DownloadData(RawStoreBase + relPath);
            }
        }

        private void InstallStoreItemAsync(StoreItem item, NeoButton btn)
        {
            if (item.InfoOnly || item.BuiltIn)
            {
                MessageBox.Show(item.Desc, item.Title + (item.BuiltIn ? " — Installed" : ""), MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            if (item.MipsOnly && ActiveDevice().Arch != "mipsel")
            {
                MessageBox.Show("This prebuilt core is HiChip MIPS-only.\r\nSwitch Target Device to HiChip E3100.", item.Title, MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            if (string.IsNullOrEmpty(_detectedSdRoot) && !_detectedMtp)
            {
                MessageBox.Show(
                    "No Arcadia SD card or USB-C OTG device detected.\r\n\r\n" +
                    "Either:\r\n" +
                    "1. Click [Open Card (Mount)] on the ACTIONS tab with your SD card inserted, OR\r\n" +
                    "2. Plug the powered-on console's bottom USB-C OTG port into Windows (mounts as Arcadia OS),\r\n" +
                    "then click REFRESH DEVICE.",
                    "Device Not Found", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            if (IsItemInstalledLocal(item))
            {
                DialogResult dr = MessageBox.Show(item.Title + " is already installed on this card.\r\nReinstall / overwrite it?", "Already Installed", MessageBoxButtons.YesNo, MessageBoxIcon.Question);
                if (dr != DialogResult.Yes) return;
            }

            btn.Enabled = false;
            btn.Text = "WORKING...";
            btn.Invalidate();

            Task.Run(() =>
            {
                try
                {
                    SetStoreStatus("Downloading " + item.Title + "...");
                    byte[] data;
                    if (!string.IsNullOrEmpty(item.DownloadUrl))
                    {
                        using (WebClient wc = new WebClient())
                        {
                            wc.Headers.Add("User-Agent", "Project-Arcadia-Manager");
                            data = wc.DownloadData(item.DownloadUrl);
                        }
                        if (!string.IsNullOrEmpty(item.ExpectedSha256))
                        {
                            using (var sha = System.Security.Cryptography.SHA256.Create())
                            {
                                string got = BitConverter.ToString(sha.ComputeHash(data)).Replace("-", "").ToLowerInvariant();
                                if (got != item.ExpectedSha256.ToLowerInvariant())
                                    throw new Exception("SHA-256 mismatch! Expected " + item.ExpectedSha256.Substring(0, 12) + "... got " + got.Substring(0, 12) + "...");
                            }
                        }
                        if (item.IsZipCore)
                        {
                            using (var ms = new MemoryStream(data))
                            using (var z = new System.IO.Compression.ZipArchive(ms, System.IO.Compression.ZipArchiveMode.Read))
                            {
                                System.IO.Compression.ZipArchiveEntry soEntry = null;
                                foreach (var e in z.Entries)
                                {
                                    if (e.Name.EndsWith(".so", StringComparison.OrdinalIgnoreCase)) { soEntry = e; break; }
                                }
                                if (soEntry == null) throw new Exception("No .so core found inside downloaded zip.");
                                using (var es = soEntry.Open())
                                using (var outMs = new MemoryStream())
                                {
                                    es.CopyTo(outMs);
                                    data = outMs.ToArray();
                                }
                            }
                        }
                    }
                    else
                    {
                        data = FetchStoreBytes(item.FileRel);
                    }

                    byte[] coverData = null;
                    if (!string.IsNullOrEmpty(item.CoverRel))
                    {
                        try { coverData = FetchStoreBytes(item.CoverRel); } catch { }
                    }

                    if (!string.IsNullOrEmpty(_detectedSdRoot))
                    {
                        string dst = Path.Combine(_detectedSdRoot, item.DestSub);
                        Directory.CreateDirectory(Path.GetDirectoryName(dst));
                        File.WriteAllBytes(dst, data);
                        if (coverData != null && !string.IsNullOrEmpty(item.CoverDest))
                        {
                            string cdst = Path.Combine(_detectedSdRoot, item.CoverDest);
                            Directory.CreateDirectory(Path.GetDirectoryName(cdst));
                            File.WriteAllBytes(cdst, coverData);
                        }
                    }
                    else
                    {
                        string tmp = Path.Combine(Path.GetTempPath(), "arcadia-store-" + item.Id);
                        Directory.CreateDirectory(tmp);
                        string localFile = Path.Combine(tmp, Path.GetFileName(item.DestSub));
                        File.WriteAllBytes(localFile, data);
                        CopyFileToMtp(localFile, Path.GetDirectoryName(item.DestSub));
                        if (coverData != null && !string.IsNullOrEmpty(item.CoverDest))
                        {
                            string localCov = Path.Combine(tmp, Path.GetFileName(item.CoverDest));
                            File.WriteAllBytes(localCov, coverData);
                            CopyFileToMtp(localCov, Path.GetDirectoryName(item.CoverDest));
                        }
                    }

                    Invoke((Action)(() =>
                    {
                        SetStoreStatus("Installed " + item.Title + ". Restart UI on console to see it.");
                        RenderStoreList();
                    }));
                }
                catch (Exception ex)
                {
                    Invoke((Action)(() =>
                    {
                        btn.Enabled = true;
                        btn.Text = "RETRY";
                        btn.FillColor = _th.Coral;
                        btn.Invalidate();
                        SetStoreStatus("Failed: " + ex.Message);
                    }));
                }
            });
        }

        private void CopyFileToMtp(string localFile, string gamesRelDir)
        {
            CopyFileToMtpStorage(localFile, "Games", gamesRelDir);
        }

        private Panel BuildScreenPage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };

            _scrModeBar = new Panel { Dock = DockStyle.Top, Height = 44, Padding = new Padding(2, 2, 2, 6) };
            TableLayoutPanel modeGrid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, RowCount = 1 };
            modeGrid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            modeGrid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            _scrModeMirrorBtn = new NeoButton { Text = "CONSOLE -> PC  (LIVE MIRROR :7475)", Dock = DockStyle.Fill, Margin = new Padding(0, 0, 4, 0), ShadowOffset = 3, Font = new Font("Segoe UI", 8.6f, FontStyle.Bold) };
            _scrModeSecondBtn = new NeoButton { Text = "PC -> CONSOLE  (2ND SCREEN :7474)", Dock = DockStyle.Fill, Margin = new Padding(4, 0, 0, 0), ShadowOffset = 3, Font = new Font("Segoe UI", 8.6f, FontStyle.Bold) };
            _scrModeMirrorBtn.Click += (s, e) => SetScreenMode(true);
            _scrModeSecondBtn.Click += (s, e) => SetScreenMode(false);
            modeGrid.Controls.Add(_scrModeMirrorBtn, 0, 0);
            modeGrid.Controls.Add(_scrModeSecondBtn, 1, 0);
            _scrModeBar.Controls.Add(modeGrid);

            TableLayoutPanel grid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, RowCount = 1 };
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 46f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 54f));

            _cardScrCfg = new NeoCard { Dock = DockStyle.Fill, HeaderText = "01  CONSOLE -> PC LIVE MIRROR  (USB)", Margin = new Padding(2, 0, 6, 4) };
            _scrInfoLbl = new Label
            {
                Location = new Point(16, 36), Size = new Size(406, 40), Font = new Font("Segoe UI", 8.2f),
                UseMnemonic = false,
                Text = "R36S > Settings > USB > PC 2nd Screen (auto-connects).\r\nButtons fire DECK tab macros while mirroring."
            };
            _scrIpLbl = new Label { Text = "Console USB IP:", Location = new Point(16, 82), AutoSize = true, Font = new Font("Segoe UI", 8.4f, FontStyle.Bold) };
            _scrIpBox = new TextBox { Location = new Point(16, 100), Size = new Size(256, 25), Font = new Font("Consolas", 9.6f), BorderStyle = BorderStyle.FixedSingle, Text = "192.168.77.1" };
            _scrDetectBtn = new NeoButton { Text = "DETECT IP", Size = new Size(138, 28), Location = new Point(282, 99), ShadowOffset = 3 };
            _scrDetectBtn.Click += (s, e) => DetectConsoleUsbIpAsync();

            _scrSrcLbl = new Label { Text = "Capture Source:", Location = new Point(16, 134), AutoSize = true, Font = new Font("Segoe UI", 8.4f, FontStyle.Bold) };
            _scrSrcBox = new ComboBox { Location = new Point(16, 152), Size = new Size(268, 25), DropDownStyle = ComboBoxStyle.DropDownList, Font = new Font("Segoe UI", 8.8f) };
            for (int i = 0; i < Screen.AllScreens.Length; i++)
                _scrSrcBox.Items.Add("Monitor " + (i + 1) + " (" + Screen.AllScreens[i].Bounds.Width + "x" + Screen.AllScreens[i].Bounds.Height + ")");
            _scrSrcBox.Items.Add("Custom Region (Chat / Window)");
            _scrSrcBox.SelectedIndex = 0;

            _scrFpsLbl = new Label { Text = "FPS:", Location = new Point(296, 134), AutoSize = true, Font = new Font("Segoe UI", 8.4f, FontStyle.Bold) };
            _scrFpsBox = new ComboBox { Location = new Point(296, 152), Size = new Size(124, 25), DropDownStyle = ComboBoxStyle.DropDownList, Font = new Font("Segoe UI", 8.8f) };
            _scrFpsBox.Items.AddRange(new object[] { "5 FPS (Chat)", "10 FPS", "15 FPS" });
            _scrFpsBox.SelectedIndex = 1;

            _scrRegLbl = new Label { Text = "Custom Region (X, Y, W, H):", Location = new Point(16, 186), AutoSize = true, Font = new Font("Segoe UI", 8.4f, FontStyle.Bold) };
            _scrX = new NumericUpDown { Location = new Point(16, 204), Size = new Size(68, 24), Maximum = 7680, Value = 0 };
            _scrY = new NumericUpDown { Location = new Point(90, 204), Size = new Size(68, 24), Maximum = 4320, Value = 0 };
            _scrW = new NumericUpDown { Location = new Point(164, 204), Size = new Size(68, 24), Minimum = 160, Maximum = 3840, Value = 640 };
            _scrH = new NumericUpDown { Location = new Point(238, 204), Size = new Size(68, 24), Minimum = 120, Maximum = 2160, Value = 480 };
            _scrCenterBtn = new NeoButton { Text = "640x480", Size = new Size(106, 27), Location = new Point(314, 202), ShadowOffset = 2 };
            _scrCenterBtn.Click += (s, e) =>
            {
                var b = Screen.PrimaryScreen.Bounds;
                _scrX.Value = Math.Max(0, (b.Width - 640) / 2);
                _scrY.Value = Math.Max(0, (b.Height - 480) / 2);
                _scrW.Value = 640; _scrH.Value = 480;
                _scrSrcBox.SelectedIndex = _scrSrcBox.Items.Count - 1;
            };

            _scrAutoChk = new CheckBox { Text = "Auto-connect when R36S opens PC 2nd Screen", Location = new Point(16, 238), Size = new Size(404, 22), Checked = true, Font = new Font("Segoe UI", 8.3f, FontStyle.Bold) };
            _scrStartBtn = new NeoButton { Text = "START MIRROR", Size = new Size(262, 42), Location = new Point(16, 268), ShadowOffset = 4 };
            _scrStartBtn.Click += (s, e) => { if (_scrRunning) StopMirror(); else StartMirror(); };
            _scrWinDispBtn = new NeoButton { Text = "SYSTEM > DISPLAY", Size = new Size(134, 42), Location = new Point(286, 268), ShadowOffset = 3, Font = new Font("Segoe UI", 7.6f, FontStyle.Bold) };
            _scrWinDispBtn.Click += (s, e) => { try { Process.Start("ms-settings:display"); } catch { } };

            _scrStatusLbl = new Label
            {
                Location = new Point(16, 322), Size = new Size(404, 128), Font = new Font("Segoe UI", 8.2f),
                UseMnemonic = false,
                Text = "Auto-connect ON (watching 192.168.77.1:7474).\r\n\r\nFor an EXTENDED desktop inside Windows System > Display, install a free virtual display driver (ParsecVDD or IddSampleDriver), then pick it in Capture Source above. Without a driver, this mirrors directly over USB!"
            };
            _cardScrCfg.Controls.AddRange(new Control[] { _scrInfoLbl, _scrIpLbl, _scrIpBox, _scrDetectBtn, _scrSrcLbl, _scrSrcBox, _scrFpsLbl, _scrFpsBox, _scrRegLbl, _scrX, _scrY, _scrW, _scrH, _scrCenterBtn, _scrAutoChk, _scrStartBtn, _scrWinDispBtn, _scrStatusLbl });

            // Console -> PC Mirror panel (shares _cardScrCfg cleanly when active)
            _mirPanel = new Panel { Location = new Point(10, 32), Size = new Size(418, 412) };
            _mirInfoLbl = new Label
            {
                Location = new Point(6, 6), Size = new Size(404, 52), Font = new Font("Segoe UI", 8.4f),
                UseMnemonic = false,
                Text = "Mirrors your R36S screen live at native resolution over USB.\r\nOn R36S: Settings > USB > Mirror to PC (ON :7475).\r\nRuns in background so games & menus mirror cleanly!"
            };
            _mirIpLbl = new Label { Text = "Console USB IP:", Location = new Point(6, 68), AutoSize = true, Font = new Font("Segoe UI", 8.4f, FontStyle.Bold) };
            _mirIpBox = new TextBox { Location = new Point(6, 86), Size = new Size(256, 25), Font = new Font("Consolas", 9.6f), BorderStyle = BorderStyle.FixedSingle, Text = "192.168.77.1" };
            _mirDetectBtn = new NeoButton { Text = "DETECT IP", Size = new Size(138, 28), Location = new Point(272, 85), ShadowOffset = 3 };
            _mirDetectBtn.Click += (s, e) => DetectConsoleUsbIpAsync();
            _mirAutoChk = new CheckBox { Text = "Auto-connect when Console Mirror turns ON (:7475)", Location = new Point(6, 126), Size = new Size(404, 24), Checked = true, Font = new Font("Segoe UI", 8.3f, FontStyle.Bold) };
            _mirStartBtn = new NeoButton { Text = "START CONSOLE MIRROR", Size = new Size(404, 48), Location = new Point(6, 162), ShadowOffset = 4, Font = new Font("Segoe UI", 9.4f, FontStyle.Bold) };
            _mirStartBtn.Click += (s, e) => { if (_mirRunning) StopConsoleMirror(); else StartConsoleMirror(); };
            _mirStatusLbl = new Label
            {
                Location = new Point(6, 224), Size = new Size(404, 170), Font = new Font("Consolas", 8.5f),
                UseMnemonic = false,
                Text = "Idle — waiting for R36S Mirror (:7475).\r\n\r\nPipeline:\r\n  * Native framebuffer resolution (no blur)\r\n  * Dirty-row RLE delta + raw fallback (AMRD/AMRF)\r\n  * TCP_NODELAY + single reusable Bitmap (no tearing)\r\n  * Sharp nearest-neighbor scaling in Fullscreen"
            };
            _mirPanel.Controls.AddRange(new Control[] { _mirInfoLbl, _mirIpLbl, _mirIpBox, _mirDetectBtn, _mirAutoChk, _mirStartBtn, _mirStatusLbl });
            _cardScrCfg.Controls.Add(_mirPanel);

            _cardScrPrev = new NeoCard { Dock = DockStyle.Fill, HeaderText = "02  LIVE NATIVE PREVIEW  (DOUBLE-CLICK = FULLSCREEN)", Margin = new Padding(6, 0, 2, 4) };
            _scrPrevPic = new SharpCanvas
            {
                Location = new Point(22, 48), Size = new Size(468, 351),
                BackColor = Color.Black, BorderStyle = BorderStyle.FixedSingle,
                Cursor = Cursors.Hand
            };
            _scrPrevPic.DoubleClick += (s, e) => ToggleScreenFullscreen();
            _scrFullBtn = new NeoButton { Text = "FULLSCREEN  (F11 / ESC TO EXIT)", Size = new Size(468, 38), Location = new Point(22, 408), ShadowOffset = 3, Font = new Font("Segoe UI", 8.2f, FontStyle.Bold) };
            _scrFullBtn.Click += (s, e) => ToggleScreenFullscreen();
            _cardScrPrev.Controls.Add(_scrPrevPic);
            _cardScrPrev.Controls.Add(_scrFullBtn);

            // Auto-connect watcher (watches :7475 in Mirror mode, :7474 in 2nd Screen mode)
            _scrAutoTimer = new System.Windows.Forms.Timer { Interval = 2000 };
            _scrAutoTimer.Tick += (s, e) =>
            {
                if (_scrMirrorMode) ProbeAutoConnectMirror();
                else ProbeAutoConnectScreen();
            };
            _scrAutoTimer.Start();

            grid.Controls.Add(_cardScrCfg, 0, 0);
            grid.Controls.Add(_cardScrPrev, 1, 0);
            p.Controls.Add(grid);
            p.Controls.Add(_scrModeBar);
            SetScreenMode(true);
            FormClosing += (s, e) =>
            {
                _scrRunning = false;
                _mirRunning = false;
                if (_scrAutoTimer != null) _scrAutoTimer.Stop();
                if (_scrFullForm != null && !_scrFullForm.IsDisposed) { _scrFullForm.Close(); }
            };
            return p;
        }

        private void SetScreenMode(bool mirror)
        {
            _scrMirrorMode = mirror;
            if (mirror && _scrRunning) StopMirror();
            if (!mirror && _mirRunning) StopConsoleMirror();
            if (_mirPanel != null) _mirPanel.Visible = mirror;
            foreach (Control c in new Control[] { _scrInfoLbl, _scrIpLbl, _scrIpBox, _scrDetectBtn, _scrSrcLbl, _scrSrcBox, _scrFpsLbl, _scrFpsBox, _scrRegLbl, _scrX, _scrY, _scrW, _scrH, _scrCenterBtn, _scrAutoChk, _scrStartBtn, _scrWinDispBtn, _scrStatusLbl })
            {
                if (c != null) c.Visible = !mirror;
            }
            if (_cardScrCfg != null)
            {
                _cardScrCfg.HeaderText = mirror ? "01  CONSOLE -> PC LIVE MIRROR  (USB :7475)" : "01  PC -> CONSOLE 2ND SCREEN  (USB :7474)";
                _cardScrCfg.Invalidate();
            }
            if (_scrModeMirrorBtn != null && _scrModeSecondBtn != null)
            {
                _scrModeMirrorBtn.FillColor = mirror ? _th.Mint : _th.NeutralBtn;
                _scrModeMirrorBtn.InkColor = mirror ? Color.FromArgb(17, 17, 17) : _th.Text;
                _scrModeSecondBtn.FillColor = mirror ? _th.NeutralBtn : _th.Sky;
                _scrModeSecondBtn.InkColor = mirror ? _th.Text : Color.FromArgb(17, 17, 17);
                _scrModeMirrorBtn.Invalidate();
                _scrModeSecondBtn.Invalidate();
            }
        }

        private void ToggleScreenFullscreen()
        {
            if (_scrFullForm != null && !_scrFullForm.IsDisposed)
            {
                _scrFullForm.Close();
                return;
            }

            var targetScreen = Screen.FromControl(this);
            var ff = new Form
            {
                FormBorderStyle = FormBorderStyle.None,
                BackColor = Color.Black,
                StartPosition = FormStartPosition.Manual,
                Bounds = targetScreen.Bounds,
                TopMost = true,
                KeyPreview = true,
                ShowInTaskbar = false,
                Text = "Arcadia Mirror"
            };
            var fp = new SharpCanvas
            {
                Dock = DockStyle.Fill,
                BackColor = Color.Black,
                Image = _scrPrevPic != null ? _scrPrevPic.Image : null,
                SyncLock = _mirLock
            };
            fp.DoubleClick += (s, e) => ff.Close();
            ff.KeyDown += (s, e) =>
            {
                if (e.KeyCode == Keys.Escape || e.KeyCode == Keys.F11 || (e.Alt && e.KeyCode == Keys.Enter))
                {
                    e.Handled = true;
                    ff.Close();
                }
            };
            ff.FormClosed += (s, e) =>
            {
                fp.Image = null;
                _scrFullPic = null;
                _scrFullForm = null;
                if (_scrFullBtn != null)
                {
                    _scrFullBtn.Text = "FULLSCREEN  (F11 / ESC TO EXIT)";
                    _scrFullBtn.Invalidate();
                }
                Activate();
            };
            ff.Controls.Add(fp);
            _scrFullForm = ff;
            _scrFullPic = fp;
            if (_scrFullBtn != null)
            {
                _scrFullBtn.Text = "EXIT FULLSCREEN  (F11 / ESC)";
                _scrFullBtn.Invalidate();
            }
            ff.Show(this);
            ff.Focus();
        }

        private void ProbeAutoConnectMirror()
        {
            if (_mirRunning || _mirAutoProbing || _mirAutoChk == null || !_mirAutoChk.Checked) return;
            string curIp = _mirIpBox != null ? _mirIpBox.Text.Trim() : "";
            _mirAutoProbing = true;
            Task.Run(() =>
            {
                try
                {
                    string[] candidates = string.IsNullOrEmpty(curIp) ? new[] { "192.168.77.1", "192.168.7.2" } : new[] { curIp, "192.168.77.1", "192.168.7.2" };
                    foreach (string ip in candidates)
                    {
                        try
                        {
                            using (var tc = new System.Net.Sockets.TcpClient())
                            {
                                var ar = tc.BeginConnect(ip, 7475, null, null);
                                if (ar.AsyncWaitHandle.WaitOne(300) && tc.Connected)
                                {
                                    tc.EndConnect(ar);
                                    BeginInvoke(new Action(() =>
                                    {
                                        if (!_mirRunning && _scrMirrorMode && _mirAutoChk.Checked)
                                        {
                                            _mirIpBox.Text = ip;
                                            Log("[Mirror] Auto-detected R36S Live Mirror at " + ip + ":7475 — connecting!");
                                            StartConsoleMirror();
                                        }
                                    }));
                                    break;
                                }
                            }
                        }
                        catch { }
                    }
                }
                finally { _mirAutoProbing = false; }
            });
        }

        private static bool ReadExact(Stream s, byte[] buf, int offset, int count)
        {
            int got = 0;
            while (got < count)
            {
                int r = s.Read(buf, offset + got, count - got);
                if (r <= 0) return false;
                got += r;
            }
            return true;
        }

        private static int Rgb565ToPArgb(int p)
        {
            int r = (p >> 11) & 0x1F;
            int g = (p >> 5) & 0x3F;
            int b = p & 0x1F;
            r = (r << 3) | (r >> 2);
            g = (g << 2) | (g >> 4);
            b = (b << 3) | (b >> 2);
            return unchecked((int)0xFF000000u) | (r << 16) | (g << 8) | b;
        }

        private static bool DecodeRle565IntoArgb(byte[] pay, int start, int len, int[] dst, int dstOffset, int maxPx)
        {
            int ip = start, end = start + len, op = 0;
            while (ip + 4 <= end)
            {
                int run = pay[ip] | (pay[ip + 1] << 8);
                int px565 = pay[ip + 2] | (pay[ip + 3] << 8);
                ip += 4;
                if (run <= 0 || op + run > maxPx) return false;
                int c = Rgb565ToPArgb(px565);
                for (int i = 0; i < run; i++) dst[dstOffset + op++] = c;
            }
            return ip == end && op == maxPx;
        }

        private bool ApplyMirrorPacket(string magic, int w, int h, byte[] pay, int plen)
        {
            if (w <= 0 || h <= 0 || w > 1280 || h > 960) return false;
            int total = w * h;
            lock (_mirLock)
            {
                if (_mirBmp == null || _mirW != w || _mirH != h || _mirArgb == null || _mirArgb.Length != total)
                {
                    if (_mirBmp != null) _mirBmp.Dispose();
                    _mirBmp = new Bitmap(w, h, System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
                    _mirArgb = new int[total];
                    _mirW = w;
                    _mirH = h;
                }
                if (magic == "AMRU")
                {
                    if (plen != total * 2) return false;
                    for (int i = 0; i < total; i++)
                        _mirArgb[i] = Rgb565ToPArgb(pay[i * 2] | (pay[i * 2 + 1] << 8));
                }
                else if (magic == "AMRF")
                {
                    if (!DecodeRle565IntoArgb(pay, 0, plen, _mirArgb, 0, total)) return false;
                }
                else if (magic == "AMRD")
                {
                    int ip = 0;
                    while (ip + 4 <= plen)
                    {
                        int y = pay[ip] | (pay[ip + 1] << 8);
                        int rl = pay[ip + 2] | (pay[ip + 3] << 8);
                        ip += 4;
                        if (y < 0 || y >= h || rl <= 0 || ip + rl > plen) return false;
                        if (!DecodeRle565IntoArgb(pay, ip, rl, _mirArgb, y * w, w)) return false;
                        ip += rl;
                    }
                    if (ip != plen) return false;
                }
                else return false;

                var bd = _mirBmp.LockBits(new Rectangle(0, 0, w, h), System.Drawing.Imaging.ImageLockMode.WriteOnly, System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
                System.Runtime.InteropServices.Marshal.Copy(_mirArgb, 0, bd.Scan0, total);
                _mirBmp.UnlockBits(bd);
            }
            return true;
        }

        private void StartConsoleMirror()
        {
            string ip = _mirIpBox.Text.Trim();
            if (string.IsNullOrEmpty(ip))
            {
                MessageBox.Show("Enter the R36S USB IP address (shown on Settings > USB).", "IP Required");
                return;
            }
            _mirRunning = true;
            _mirStartBtn.Text = "STOP MIRROR";
            _mirStartBtn.FillColor = _th.Coral;
            _mirStartBtn.Invalidate();
            _mirStatusLbl.Text = "Connecting to " + ip + ":7475 ...";

            Task.Run(() =>
            {
                System.Net.Sockets.TcpClient cli = null;
                try
                {
                    cli = new System.Net.Sockets.TcpClient();
                    cli.NoDelay = true;
                    cli.ReceiveBufferSize = 262144;
                    cli.ReceiveTimeout = 4000;
                    cli.Connect(ip, 7475);
                    var ns = cli.GetStream();

                    byte[] hdr = new byte[12];
                    byte[] pay = new byte[1280 * 960 * 2];
                    byte[] keyReq = System.Text.Encoding.ASCII.GetBytes("KEY\n");
                    int frames = 0;
                    long bytesWin = 0;
                    var fpsSw = Stopwatch.StartNew();

                    while (_mirRunning && cli.Connected)
                    {
                        if (!ReadExact(ns, hdr, 0, 12)) break;
                        string magic = System.Text.Encoding.ASCII.GetString(hdr, 0, 4);
                        int w = hdr[4] | (hdr[5] << 8);
                        int h = hdr[6] | (hdr[7] << 8);
                        uint ulen = (uint)(hdr[8] | (hdr[9] << 8) | (hdr[10] << 16) | (hdr[11] << 24));
                        if (w <= 0 || h <= 0 || w > 1280 || h > 960 || ulen == 0 || ulen > (uint)pay.Length) break;
                        int plen = (int)ulen;
                        if (!ReadExact(ns, pay, 0, plen)) break;

                        if (!ApplyMirrorPacket(magic, w, h, pay, plen))
                        {
                            try { ns.Write(keyReq, 0, keyReq.Length); } catch { break; }
                            continue;
                        }
                        frames++;
                        bytesWin += 12 + plen;

                        BeginInvoke(new Action(() =>
                        {
                            Bitmap cur = _mirBmp;
                            if (_scrPrevPic != null) { _scrPrevPic.SyncLock = _mirLock; _scrPrevPic.Image = cur; _scrPrevPic.Invalidate(); }
                            if (_scrFullPic != null && !_scrFullPic.IsDisposed) { _scrFullPic.SyncLock = _mirLock; _scrFullPic.Image = cur; _scrFullPic.Invalidate(); }
                        }));

                        if (fpsSw.ElapsedMilliseconds >= 1000)
                        {
                            double sec = fpsSw.Elapsed.TotalSeconds;
                            double curFps = frames / sec;
                            double kbps = (bytesWin / 1024.0) / sec;
                            string stat = string.Format("LIVE  {0}x{1}  ({2})\r\n{3:0.0} FPS  |  {4:0} KB/s\r\nPacket: {5}  |  TCP_NODELAY\r\n\r\nTip: Double-click the preview or press\r\nFULLSCREEN (F11 / Esc to exit).", w, h, ip, curFps, kbps, magic);
                            frames = 0; bytesWin = 0; fpsSw.Restart();
                            BeginInvoke(new Action(() => { if (_mirStatusLbl != null) _mirStatusLbl.Text = stat; }));
                        }
                    }
                }
                catch (Exception ex)
                {
                    BeginInvoke(new Action(() =>
                    {
                        if (_mirStatusLbl != null)
                            _mirStatusLbl.Text = "Mirror stopped: " + ex.Message + "\r\nEnable R36S > Settings > USB > Mirror to PC.";
                    }));
                }
                finally
                {
                    try { if (cli != null) cli.Close(); } catch { }
                    BeginInvoke(new Action(StopConsoleMirror));
                }
            });
        }

        private void StopConsoleMirror()
        {
            _mirRunning = false;
            if (_mirStartBtn != null)
            {
                _mirStartBtn.Text = "START CONSOLE MIRROR";
                _mirStartBtn.FillColor = _th.Mint;
                _mirStartBtn.Invalidate();
            }
        }

        private void ProbeAutoConnectScreen()
        {
            if (_scrRunning || _scrAutoProbing || _scrAutoChk == null || !_scrAutoChk.Checked) return;
            string curIp = _scrIpBox.Text.Trim();
            _scrAutoProbing = true;
            Task.Run(() =>
            {
                try
                {
                    string[] candidates = string.IsNullOrEmpty(curIp) ? new[] { "192.168.77.1", "192.168.7.2" } : new[] { curIp, "192.168.77.1", "192.168.7.2" };
                    foreach (string ip in candidates)
                    {
                        try
                        {
                            using (var tc = new System.Net.Sockets.TcpClient())
                            {
                                var ar = tc.BeginConnect(ip, 7474, null, null);
                                if (ar.AsyncWaitHandle.WaitOne(350) && tc.Connected)
                                {
                                    tc.EndConnect(ar);
                                    BeginInvoke(new Action(() =>
                                    {
                                        if (!_scrRunning && _scrAutoChk.Checked)
                                        {
                                            _scrIpBox.Text = ip;
                                            Log("[Screen] Auto-detected R36S PC 2nd Screen at " + ip + ":7474 — starting mirror!");
                                            StartMirror();
                                        }
                                    }));
                                    break;
                                }
                            }
                        }
                        catch { }
                    }
                }
                finally { _scrAutoProbing = false; }
            });
        }

        private static byte HidToVk(byte hid)
        {
            if (hid >= 0x04 && hid <= 0x1D) return (byte)('A' + (hid - 0x04));
            if (hid >= 0x1E && hid <= 0x26) return (byte)('1' + (hid - 0x1E));
            if (hid == 0x27) return (byte)'0';
            if (hid >= 0x3A && hid <= 0x45) return (byte)(0x70 + (hid - 0x3A)); // F1..F12
            switch (hid)
            {
                case 0x28: return 0x0D; // Enter
                case 0x29: return 0x1B; // Esc
                case 0x2A: return 0x08; // Backspace
                case 0x2B: return 0x09; // Tab
                case 0x2C: return 0x20; // Space
                case 0x2D: return 0xBD; // -
                case 0x2E: return 0xBB; // =
                case 0x36: return 0xBC; // ,
                case 0x37: return 0xBE; // .
                case 0x38: return 0xBF; // /
                default: return 0;
            }
        }

        private static void ExecWin32SingleStep(string step)
        {
            step = (step ?? "").Trim();
            if (step.StartsWith("KEY "))
            {
                string[] ps = step.Substring(4).Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                if (ps.Length >= 2)
                {
                    byte mod = Convert.ToByte(ps[0].Replace("0x", ""), 16);
                    byte hid = Convert.ToByte(ps[1].Replace("0x", ""), 16);
                    byte vk = HidToVk(hid);
                    if ((mod & 0x01) != 0) keybd_event(0x11, 0, 0, UIntPtr.Zero); // Ctrl
                    if ((mod & 0x02) != 0) keybd_event(0x10, 0, 0, UIntPtr.Zero); // Shift
                    if ((mod & 0x04) != 0) keybd_event(0x12, 0, 0, UIntPtr.Zero); // Alt
                    if ((mod & 0x08) != 0) keybd_event(0x5B, 0, 0, UIntPtr.Zero); // LWin
                    if (vk != 0) { keybd_event(vk, 0, 0, UIntPtr.Zero); System.Threading.Thread.Sleep(25); keybd_event(vk, 0, 2, UIntPtr.Zero); }
                    if ((mod & 0x08) != 0) keybd_event(0x5B, 0, 2, UIntPtr.Zero);
                    if ((mod & 0x04) != 0) keybd_event(0x12, 0, 2, UIntPtr.Zero);
                    if ((mod & 0x02) != 0) keybd_event(0x10, 0, 2, UIntPtr.Zero);
                    if ((mod & 0x01) != 0) keybd_event(0x11, 0, 2, UIntPtr.Zero);
                }
            }
            else if (step.StartsWith("MEDIA "))
            {
                string hx = step.Substring(6).Trim().Replace("0x", "");
                int usage = Convert.ToInt32(hx, 16);
                byte vk = usage == 0xCD ? (byte)0xB3 : (usage == 0xB5 ? (byte)0xB0 : (usage == 0xB6 ? (byte)0xB1 : (usage == 0xE2 ? (byte)0xAD : (byte)0)));
                if (vk != 0) { keybd_event(vk, 0, 0, UIntPtr.Zero); keybd_event(vk, 0, 2, UIntPtr.Zero); }
            }
            else if (step.StartsWith("CLICK "))
            {
                int mask = 1; int.TryParse(step.Substring(6).Trim(), out mask);
                if ((mask & 1) != 0) { mouse_event(0x02, 0, 0, 0, UIntPtr.Zero); System.Threading.Thread.Sleep(20); mouse_event(0x04, 0, 0, 0, UIntPtr.Zero); }
                if ((mask & 2) != 0) { mouse_event(0x08, 0, 0, 0, UIntPtr.Zero); System.Threading.Thread.Sleep(20); mouse_event(0x10, 0, 0, 0, UIntPtr.Zero); }
                if ((mask & 4) != 0) { mouse_event(0x20, 0, 0, 0, UIntPtr.Zero); System.Threading.Thread.Sleep(20); mouse_event(0x40, 0, 0, 0, UIntPtr.Zero); }
            }
            else if (step.StartsWith("MOVE "))
            {
                string[] ps = step.Substring(5).Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                int dx = 0, dy = 0;
                if (ps.Length >= 2 && int.TryParse(ps[0], out dx) && int.TryParse(ps[1], out dy))
                    mouse_event(0x01, dx, dy, 0, UIntPtr.Zero);
            }
            else if (step.StartsWith("SCROLL "))
            {
                int dz = 0;
                if (int.TryParse(step.Substring(7).Trim(), out dz))
                    mouse_event(0x0800, 0, 0, dz * 120, UIntPtr.Zero);
            }
            else if (step.StartsWith("WAIT "))
            {
                int ms = 0;
                if (int.TryParse(step.Substring(5).Trim(), out ms))
                    System.Threading.Thread.Sleep(Math.Max(0, Math.Min(5000, ms)));
            }
            else if (step.StartsWith("TYPE "))
            {
                SendKeys.SendWait(step.Substring(5));
            }
            else if (step.StartsWith("APP ", StringComparison.OrdinalIgnoreCase))
            {
                string appPath = step.Substring(4).Trim().Trim('"');
                if (!string.IsNullOrEmpty(appPath))
                    Process.Start(new ProcessStartInfo(appPath) { UseShellExecute = true });
            }
        }

        private void ExecuteDeckTileOnPc(int tileIdx)
        {
            if (_deckTiles == null || tileIdx < 0 || tileIdx >= _deckTiles.Count) return;
            DeckTile t = _deckTiles[tileIdx];
            Task.Run(() =>
            {
                try
                {
                    if (t.Kind == "MACRO")
                    {
                        foreach (string st in t.Value.Split(';')) ExecWin32SingleStep(st);
                    }
                    else if (t.Kind == "APP")
                    {
                        ExecWin32SingleStep("APP " + t.Value);
                    }
                    else if (t.Kind == "MEDIA")
                    {
                        ExecWin32SingleStep("MEDIA " + t.Value);
                    }
                    else
                    {
                        ExecWin32SingleStep("KEY " + t.Value);
                    }
                    Log("[Screen+Deck] Fired tile " + (tileIdx + 1) + ": " + t.Label);
                }
                catch (Exception ex) { Log("[Screen+Deck] Error: " + ex.Message); }
            });
        }

        private void DetectConsoleUsbIpAsync()
        {
            _scrStatusLbl.Text = "Scanning USB network link...";
            Task.Run(() =>
            {
                string found = "192.168.77.1";
                try
                {
                    var psi = new ProcessStartInfo("powershell.exe", "-NoProfile -Command \"Get-NetNeighbor -AddressFamily IPv4 -ErrorAction SilentlyContinue | Where-Object { $_.IPAddress -like '192.168.77.*' -or $_.IPAddress -like '192.168.7.*' -or $_.IPAddress -like '192.168.42.*' -or $_.IPAddress -like '172.16.*' } | Select-Object -ExpandProperty IPAddress -First 1\"")
                    { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true };
                    using (var pr = Process.Start(psi))
                    {
                        string o = pr.StandardOutput.ReadToEnd().Trim();
                        pr.WaitForExit(3000);
                        if (!string.IsNullOrEmpty(o)) found = o.Split('\n')[0].Trim();
                    }
                }
                catch { }
                BeginInvoke(new Action(() =>
                {
                    _scrIpBox.Text = found;
                    if (_mirIpBox != null) _mirIpBox.Text = found;
                    _scrStatusLbl.Text = "Detected candidate USB IP: " + found + ":7474\r\nMake sure PC 2nd Screen is open on the R36S, then click START MIRROR.";
                    if (_mirStatusLbl != null) _mirStatusLbl.Text = "Detected candidate USB IP: " + found + ":7475\r\nEnable R36S > Settings > USB > Mirror to PC, then click START.";
                }));
            });
        }

        private static byte[] EncodeArczFrame(Bitmap bmp, out string magic)
        {
            int w = bmp.Width, h = bmp.Height;
            var bd = bmp.LockBits(new Rectangle(0, 0, w, h), System.Drawing.Imaging.ImageLockMode.ReadOnly, System.Drawing.Imaging.PixelFormat.Format32bppArgb);
            int total = w * h;
            byte[] raw = new byte[total * 2];
            byte[] argb = new byte[Math.Abs(bd.Stride) * h];
            System.Runtime.InteropServices.Marshal.Copy(bd.Scan0, argb, 0, argb.Length);
            int stride = bd.Stride;
            bmp.UnlockBits(bd);

            int o = 0;
            for (int y = 0; y < h; y++)
            {
                int row = y * stride;
                for (int x = 0; x < w; x++)
                {
                    int b = argb[row + x * 4 + 0];
                    int g = argb[row + x * 4 + 1];
                    int r = argb[row + x * 4 + 2];
                    int p565 = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
                    raw[o++] = (byte)(p565 & 0xFF);
                    raw[o++] = (byte)((p565 >> 8) & 0xFF);
                }
            }

            // Try fast RLE (ARCZ) — shrinks chat/code/UI screens 5-15x!
            var ms = new MemoryStream(65536);
            int i = 0;
            while (i < total)
            {
                byte lo = raw[i * 2], hi = raw[i * 2 + 1];
                int run = 1;
                while (i + run < total && run < 65535 && raw[(i + run) * 2] == lo && raw[(i + run) * 2 + 1] == hi) run++;
                ms.WriteByte((byte)(run & 0xFF));
                ms.WriteByte((byte)((run >> 8) & 0xFF));
                ms.WriteByte(lo);
                ms.WriteByte(hi);
                i += run;
                if (ms.Length >= raw.Length) { magic = "ARCD"; return raw; }
            }
            magic = "ARCZ";
            return ms.ToArray();
        }

        private void StartMirror()
        {
            string ip = _scrIpBox.Text.Trim();
            if (string.IsNullOrEmpty(ip)) { MessageBox.Show("Enter the R36S USB IP address (shown on Settings > USB & Transfer).", "IP Required"); return; }
            int srcIdx = _scrSrcBox.SelectedIndex;
            int fps = _scrFpsBox.SelectedIndex == 0 ? 5 : (_scrFpsBox.SelectedIndex == 2 ? 15 : 10);
            Rectangle capRect;
            if (srcIdx >= 0 && srcIdx < Screen.AllScreens.Length) capRect = Screen.AllScreens[srcIdx].Bounds;
            else capRect = new Rectangle((int)_scrX.Value, (int)_scrY.Value, (int)_scrW.Value, (int)_scrH.Value);

            _scrRunning = true;
            _scrStartBtn.Text = "STOP MIRROR";
            _scrStartBtn.FillColor = _th.Coral;
            _scrStartBtn.Invalidate();
            _scrStatusLbl.Text = "Connecting to " + ip + ":7474 ...";

            Task.Run(() =>
            {
                System.Net.Sockets.TcpClient cli = null;
                try
                {
                    cli = new System.Net.Sockets.TcpClient();
                    cli.NoDelay = true;
                    cli.Connect(ip, 7474);
                    var ns = cli.GetStream();
                    // Spawn background reader for live Stream Deck button presses sent back over the SAME TCP link!
                    Task.Run(() =>
                    {
                        try
                        {
                            using (var sr = new StreamReader(ns, System.Text.Encoding.ASCII, false, 128, true))
                            {
                                while (_scrRunning && cli.Connected)
                                {
                                    string line = sr.ReadLine();
                                    if (line == null) break;
                                    if (line.StartsWith("DECK "))
                                    {
                                        int tidx = -1;
                                        if (int.TryParse(line.Substring(5).Trim(), out tidx))
                                            ExecuteDeckTileOnPc(tidx);
                                    }
                                }
                            }
                        }
                        catch { }
                    });
                    int delayMs = 1000 / fps;
                    byte[] hdr = new byte[12];
                    int frameCnt = 0;

                    using (Bitmap srcBmp = new Bitmap(capRect.Width, capRect.Height))
                    using (Bitmap dstBmp = new Bitmap(640, 480))
                    using (Graphics gs = Graphics.FromImage(srcBmp))
                    using (Graphics gd = Graphics.FromImage(dstBmp))
                    {
                        gd.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                        while (_scrRunning)
                        {
                            var sw = Stopwatch.StartNew();
                            gs.CopyFromScreen(capRect.Location, Point.Empty, capRect.Size);
                            gd.DrawImage(srcBmp, 0, 0, 640, 480);
                            string magic;
                            byte[] pay = EncodeArczFrame(dstBmp, out magic);
                            hdr[0] = (byte)magic[0]; hdr[1] = (byte)magic[1]; hdr[2] = (byte)magic[2]; hdr[3] = (byte)magic[3];
                            hdr[4] = 640 & 0xFF; hdr[5] = (640 >> 8) & 0xFF;
                            hdr[6] = 480 & 0xFF; hdr[7] = (480 >> 8) & 0xFF;
                            int plen = pay.Length;
                            hdr[8] = (byte)(plen & 0xFF); hdr[9] = (byte)((plen >> 8) & 0xFF);
                            hdr[10] = (byte)((plen >> 16) & 0xFF); hdr[11] = (byte)((plen >> 24) & 0xFF);
                            ns.Write(hdr, 0, 12);
                            ns.Write(pay, 0, plen);
                            frameCnt++;

                            if (_scrFullForm != null || frameCnt % 2 == 0)
                            {
                                Bitmap prevCopy = new Bitmap(dstBmp);
                                int kb = plen / 1024;
                                BeginInvoke(new Action(() =>
                                {
                                    if (_scrMirrorMode) return;
                                    Image oldImg = _scrPrevPic.Image;
                                    _scrPrevPic.Image = prevCopy;
                                    _scrPrevPic.Invalidate();
                                    if (_scrFullPic != null && !_scrFullPic.IsDisposed) { _scrFullPic.Image = prevCopy; _scrFullPic.Invalidate(); }
                                    if (oldImg != null) oldImg.Dispose();
                                    _scrStatusLbl.Text = "Streaming to " + ip + ":7474\r\n" + magic + " · " + kb + " KB/frame · Frame #" + frameCnt + " (" + fps + " FPS target)";
                                }));
                            }
                            int wait = delayMs - (int)sw.ElapsedMilliseconds;
                            if (wait > 2) System.Threading.Thread.Sleep(wait);
                        }
                    }
                }
                catch (Exception ex)
                {
                    BeginInvoke(new Action(() => _scrStatusLbl.Text = "Mirror stopped: " + ex.Message + "\r\nOpen PC 2nd Screen on R36S and check USB IP."));
                }
                finally
                {
                    try { if (cli != null) cli.Close(); } catch { }
                    BeginInvoke(new Action(StopMirror));
                }
            });
        }

        private void StopMirror()
        {
            _scrRunning = false;
            if (_scrStartBtn != null)
            {
                _scrStartBtn.Text = "START MIRROR";
                _scrStartBtn.FillColor = _th.Mint;
                _scrStartBtn.Invalidate();
            }
        }

        private Panel BuildToolsPage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };
            TableLayoutPanel grid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, RowCount = 1 };
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 48f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 52f));

            // Card A: Video Converter (640x480 R36S-ready MP4)
            _cardVideoConv = new NeoCard { Dock = DockStyle.Fill, HeaderText = "VIDEO CONVERTER  (640x480 R36S MP4)", Margin = new Padding(2, 0, 6, 4) };
            _cardVideoConv.AllowDrop = true;
            _cardVideoConv.DragEnter += (s, e) => { if (e.Data.GetDataPresent(DataFormats.FileDrop)) e.Effect = DragDropEffects.Copy; };
            _cardVideoConv.DragDrop += (s, e) => { string[] fs = (string[])e.Data.GetData(DataFormats.FileDrop); if (fs.Length > 0) SetVideoSource(fs[0]); };

            Label vHint = new Label
            {
                Text = "Drop any MP4, MKV, AVI, MOV, or WebM here, or click Pick Video.\r\nConverts to fast 480x360 MPEG-4 @ 24fps + MP3 22kHz so it plays smoothly on single-core MIPS.",
                Location = new Point(16, 42), Size = new Size(368, 52), Font = new Font("Segoe UI", 8.6f, FontStyle.Regular)
            };
            _vidFfmpegLbl = new Label { Location = new Point(16, 102), Size = new Size(368, 22), Font = new Font("Segoe UI", 8.2f, FontStyle.Bold), Text = "FFmpeg: checking..." };
            _vidFileLbl = new Label { Location = new Point(16, 132), Size = new Size(368, 38), Font = new Font("Consolas", 8.3f, FontStyle.Regular), Text = "Selected: (none)" };
            _vidSendChk = new CheckBox
            {
                Text = "Copy straight to SD / USB Videos when done",
                Checked = true, Location = new Point(16, 178), Size = new Size(368, 24), Font = new Font("Segoe UI", 8.6f, FontStyle.Bold)
            };
            _vidPickBtn = new NeoButton { Text = "PICK VIDEO", Size = new Size(168, 44), Location = new Point(16, 214), ShadowOffset = 3 };
            _vidPickBtn.Click += (s, e) =>
            {
                using (OpenFileDialog ofd = new OpenFileDialog { Filter = "Videos|*.mp4;*.mkv;*.avi;*.mov;*.webm|All Files|*.*" })
                    if (ofd.ShowDialog() == DialogResult.OK) SetVideoSource(ofd.FileName);
            };
            _vidConvBtn = new NeoButton { Text = "CONVERT TO 640x480", Size = new Size(192, 44), Location = new Point(194, 214), ShadowOffset = 3 };
            _vidConvBtn.Click += (s, e) => ConvertVideoAsync();
            _vidStatusLbl = new Label { Location = new Point(16, 276), Size = new Size(368, 120), Font = new Font("Segoe UI", 8.6f, FontStyle.Regular), Text = "Tip: If FFmpeg is not installed yet, run:\r\nwinget install Gyan.FFmpeg" };

            _cardVideoConv.Controls.AddRange(new Control[] { vHint, _vidFfmpegLbl, _vidFileLbl, _vidSendChk, _vidPickBtn, _vidConvBtn, _vidStatusLbl });

            // Card B: Wallpaper Maker (pure C#, 640x480 + blur + dim + live preview)
            _cardWpMaker = new NeoCard { Dock = DockStyle.Fill, HeaderText = "WALLPAPER MAKER  (640x480 LIVE PREVIEW)", Margin = new Padding(6, 0, 2, 4) };
            _cardWpMaker.AllowDrop = true;
            _cardWpMaker.DragEnter += (s, e) => { if (e.Data.GetDataPresent(DataFormats.FileDrop)) e.Effect = DragDropEffects.Copy; };
            _cardWpMaker.DragDrop += (s, e) => { string[] fs = (string[])e.Data.GetData(DataFormats.FileDrop); if (fs.Length > 0) LoadWallpaperSource(fs[0]); };

            _wpPic = new PictureBox
            {
                Location = new Point(16, 40), Size = new Size(384, 288),
                SizeMode = PictureBoxSizeMode.Zoom, BorderStyle = BorderStyle.FixedSingle
            };
            _wpBlurLbl = new Label { Text = "Blur: 1", Location = new Point(16, 338), AutoSize = true, Font = new Font("Segoe UI", 8.4f, FontStyle.Bold) };
            _wpBlurBar = new TrackBar { Location = new Point(78, 336), AutoSize = false, Size = new Size(116, 26), Minimum = 0, Maximum = 5, Value = 1, TickStyle = TickStyle.None };
            _wpBlurBar.Scroll += (s, e) => { _wpBlurLbl.Text = "Blur: " + _wpBlurBar.Value; RenderWallpaperPreview(); };

            _wpDimLbl = new Label { Text = "Dim: 15%", Location = new Point(204, 338), AutoSize = true, Font = new Font("Segoe UI", 8.4f, FontStyle.Bold) };
            _wpDimBar = new TrackBar { Location = new Point(272, 336), AutoSize = false, Size = new Size(128, 26), Minimum = 0, Maximum = 60, Value = 15, TickStyle = TickStyle.None };
            _wpDimBar.Scroll += (s, e) => { _wpDimLbl.Text = "Dim: " + _wpDimBar.Value + "%"; RenderWallpaperPreview(); };

            _wpPickBtn = new NeoButton { Text = "PICK PHOTO", Size = new Size(120, 42), Location = new Point(16, 372), ShadowOffset = 3 };
            _wpPickBtn.Click += (s, e) =>
            {
                using (OpenFileDialog ofd = new OpenFileDialog { Filter = "Images|*.jpg;*.jpeg;*.png;*.bmp|All Files|*.*" })
                    if (ofd.ShowDialog() == DialogResult.OK) LoadWallpaperSource(ofd.FileName);
            };
            _wpSaveBtn = new NeoButton { Text = "SAVE JPG", Size = new Size(112, 42), Location = new Point(144, 372), ShadowOffset = 3 };
            _wpSaveBtn.Click += (s, e) => SaveWallpaperLocal();
            _wpSendBtn = new NeoButton { Text = "SEND TO SD", Size = new Size(134, 42), Location = new Point(264, 372), ShadowOffset = 3 };
            _wpSendBtn.Click += (s, e) => SendWallpaperToSd();

            _wpStatusLbl = new Label { Location = new Point(16, 424), Size = new Size(384, 50), Font = new Font("Segoe UI", 8.3f, FontStyle.Regular), UseMnemonic = false, Text = "Drop a photo onto this card or click Pick Photo.\r\nExports 640x480 JPG with optional blur & dim." };

            _cardWpMaker.Controls.AddRange(new Control[] { _wpPic, _wpBlurLbl, _wpBlurBar, _wpDimLbl, _wpDimBar, _wpPickBtn, _wpSaveBtn, _wpSendBtn, _wpStatusLbl });

            grid.Controls.Add(_cardVideoConv, 0, 0);
            grid.Controls.Add(_cardWpMaker, 1, 0);
            p.Controls.Add(grid);
            return p;
        }

        private void DetectFfmpeg()
        {
            string found = "";
            string local = Path.Combine(_exeDir, "ffmpeg.exe");
            if (File.Exists(local)) found = local;
            if (string.IsNullOrEmpty(found))
            {
                try
                {
                    ProcessStartInfo psi = new ProcessStartInfo("where.exe", "ffmpeg") { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true };
                    using (Process pr = Process.Start(psi))
                    {
                        string line = pr.StandardOutput.ReadLine();
                        pr.WaitForExit();
                        if (!string.IsNullOrWhiteSpace(line) && File.Exists(line.Trim())) found = line.Trim();
                    }
                }
                catch { }
            }
            if (string.IsNullOrEmpty(found))
            {
                string[] extraPaths = {
                    Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Microsoft", "WinGet", "Links", "ffmpeg.exe"),
                    @"C:\ffmpeg\bin\ffmpeg.exe",
                    Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "ffmpeg", "bin", "ffmpeg.exe"),
                    Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "scoop", "shims", "ffmpeg.exe"),
                    @"C:\ProgramData\chocolatey\bin\ffmpeg.exe"
                };
                foreach (string ep in extraPaths) { if (File.Exists(ep)) { found = ep; break; } }
            }
            if (string.IsNullOrEmpty(found))
            {
                try
                {
                    string wg = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Microsoft", "WinGet", "Packages");
                    if (Directory.Exists(wg))
                    {
                        string[] hits = Directory.GetFiles(wg, "ffmpeg.exe", SearchOption.AllDirectories);
                        if (hits.Length > 0) found = hits[0];
                    }
                }
                catch { }
            }
            _ffmpegPath = found;
            if (_vidFfmpegLbl != null)
            {
                if (!string.IsNullOrEmpty(found))
                {
                    _vidFfmpegLbl.Text = "FFmpeg: READY";
                    _vidFfmpegLbl.ForeColor = _th.Dark ? _th.Lime : Color.FromArgb(20, 110, 40);
                }
                else
                {
                    _vidFfmpegLbl.Text = "FFmpeg: NOT FOUND (click Convert to auto-install)";
                    _vidFfmpegLbl.ForeColor = _th.Coral;
                }
            }
        }

        private void OfferAutoInstallFfmpeg(bool alsoYtDlp)
        {
            string msg = alsoYtDlp
                ? "FFmpeg is not installed on this PC yet.\r\n\r\nAuto-install FFmpeg (+ yt-dlp) now using Windows winget?\r\n(One-time setup, takes ~20-40 seconds.)"
                : "FFmpeg is not installed on this PC yet.\r\n\r\nAuto-install FFmpeg now using Windows winget?\r\n(One-time setup, takes ~20-40 seconds.)";
            if (MessageBox.Show(msg, "Install FFmpeg Automatically?", MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes)
                return;

            Log("[Tools] Installing FFmpeg via winget...");
            if (_vidStatusLbl != null) _vidStatusLbl.Text = "Installing FFmpeg via winget... please wait.";
            if (_cinStatusLbl != null) _cinStatusLbl.Text = "Installing FFmpeg via winget... please wait.";

            Task.Run(() =>
            {
                try
                {
                    string pkgCmd = alsoYtDlp
                        ? "winget install --id Gyan.FFmpeg -e --accept-source-agreements --accept-package-agreements & winget install --id yt-dlp.yt-dlp -e --accept-source-agreements --accept-package-agreements"
                        : "winget install --id Gyan.FFmpeg -e --accept-source-agreements --accept-package-agreements";
                    var psi = new ProcessStartInfo("cmd.exe", "/c " + pkgCmd)
                    {
                        UseShellExecute = true, WindowStyle = ProcessWindowStyle.Normal
                    };
                    using (var pr = Process.Start(psi))
                    {
                        pr.WaitForExit();
                    }
                    SafeUi(() =>
                    {
                        DetectFfmpeg();
                        DetectYtDlp();
                        if (!string.IsNullOrEmpty(_ffmpegPath))
                        {
                            Log("[Tools] FFmpeg installed and detected: " + _ffmpegPath);
                            if (_vidStatusLbl != null) _vidStatusLbl.Text = "FFmpeg installed! Click Convert again.";
                            if (_cinStatusLbl != null) _cinStatusLbl.Text = "FFmpeg ready! Click Grab & Compress again.";
                            MessageBox.Show("FFmpeg is installed and ready!\r\nClick your button again to continue.", "FFmpeg Ready", MessageBoxButtons.OK, MessageBoxIcon.Information);
                        }
                        else
                        {
                            MessageBox.Show("winget finished, or was not available on this PC.\r\nOpening the manual FFmpeg download page — place ffmpeg.exe beside Project Arcadia Manager.exe.", "FFmpeg Not Detected Yet", MessageBoxButtons.OK, MessageBoxIcon.Information);
                            OpenUrl("https://www.gyan.dev/ffmpeg/builds/");
                        }
                    });
                }
                catch (Exception ex)
                {
                    SafeUi(() => MessageBox.Show("Could not launch winget: " + ex.Message + "\r\nPlace ffmpeg.exe beside Project Arcadia Manager.exe.", "Install Error", MessageBoxButtons.OK, MessageBoxIcon.Warning));
                }
            });
        }

        private void SetVideoSource(string path)
        {
            _vidSrcPath = path;
            _vidFileLbl.Text = "Selected:\r\n" + Path.GetFileName(path);
            _vidStatusLbl.Text = "Ready to convert to 640x480 R36S MP4.";
        }

        private void ConvertVideoAsync()
        {
            if (string.IsNullOrEmpty(_ffmpegPath)) DetectFfmpeg();
            if (string.IsNullOrEmpty(_ffmpegPath))
            {
                OfferAutoInstallFfmpeg(false);
                return;
            }
            if (string.IsNullOrEmpty(_vidSrcPath) || !File.Exists(_vidSrcPath))
            {
                MessageBox.Show("Pick a video file first.", "No Video Selected", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            string src = _vidSrcPath;
            string outName = Path.GetFileNameWithoutExtension(src) + "_r36s.mp4";
            string outPath = Path.Combine(Path.GetDirectoryName(src), outName);
            bool sendToDev = _vidSendChk.Checked;
            _vidConvBtn.Enabled = false;
            _vidConvBtn.Text = "CONVERTING...";
            _vidStatusLbl.Text = "Converting to 480x360 MPEG-4 @ 24fps + MP3 22kHz... please wait.";

            Task.Run(() =>
            {
                try
                {
                    string args = "-y -i \"" + src + "\" -vf \"scale=480:360:force_original_aspect_ratio=decrease,pad=480:360:(ow-iw)/2:(oh-ih)/2,fps=24\" " +
                                  "-c:v mpeg4 -q:v 6 -maxrate 550k -bufsize 1100k -bf 0 -g 48 -pix_fmt yuv420p " +
                                  "-c:a libmp3lame -b:a 64k -ar 22050 -ac 2 -movflags +faststart \"" + outPath + "\"";
                    ProcessStartInfo psi = new ProcessStartInfo(_ffmpegPath, args) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardError = true };
                    using (Process pr = Process.Start(psi))
                    {
                        pr.StandardError.ReadToEnd();
                        pr.WaitForExit();
                        if (pr.ExitCode != 0 || !File.Exists(outPath)) throw new Exception("FFmpeg exited with code " + pr.ExitCode);
                    }

                    string doneMsg = "Saved: " + outPath;
                    if (sendToDev)
                    {
                        if (!string.IsNullOrEmpty(_detectedSdRoot))
                        {
                            string sdRoot = Path.GetDirectoryName(Path.GetDirectoryName(_detectedSdRoot));
                            string vidDir = Path.Combine(sdRoot, "arcadia", "videos");
                            Directory.CreateDirectory(vidDir);
                            File.Copy(outPath, Path.Combine(vidDir, outName), true);
                            doneMsg = "Converted & copied to SD:\\arcadia\\videos\\" + outName;
                        }
                        else if (_detectedMtp)
                        {
                            CopyFileToMtpStorage(outPath, "Videos", "");
                            doneMsg = "Converted & sent to Arcadia OS\\Videos\\" + outName;
                        }
                    }

                    Invoke((Action)(() =>
                    {
                        _vidConvBtn.Enabled = true;
                        _vidConvBtn.Text = "CONVERT TO 640x480";
                        _vidStatusLbl.Text = doneMsg;
                        Log("[Video] " + doneMsg);
                    }));
                }
                catch (Exception ex)
                {
                    Invoke((Action)(() =>
                    {
                        _vidConvBtn.Enabled = true;
                        _vidConvBtn.Text = "CONVERT TO 640x480";
                        _vidStatusLbl.Text = "Error: " + ex.Message;
                        Log("[Video] Error: " + ex.Message);
                    }));
                }
            });
        }

        private void CopyFileToMtpStorage(string localFile, string storageName, string relDir)
        {
            string rel = (relDir ?? "").Replace('/', '\\').Trim('\\');
            string ps =
                "$sh = New-Object -ComObject Shell.Application; " +
                "$pc = $sh.NameSpace(17); " +
                "$dev = $pc.Items() | Where-Object { $_.Name -like '*Arcadia*' } | Select-Object -First 1; " +
                "if (-not $dev) { throw 'Arcadia OS USB device disconnected.' }; " +
                "$st = $dev.GetFolder.Items() | Where-Object { $_.Name -eq $env:ARC_STOR } | Select-Object -First 1; " +
                "if (-not $st) { throw ($env:ARC_STOR + ' storage not found.') }; " +
                "$cur = $st.GetFolder; " +
                "foreach ($part in ($env:ARC_REL -split '\\\\')) { " +
                "  if (-not $part) { continue }; " +
                "  $nxt = $cur.Items() | Where-Object { $_.Name -ieq $part } | Select-Object -First 1; " +
                "  if (-not $nxt) { $cur.NewFolder($part); Start-Sleep -Milliseconds 350; $nxt = $cur.Items() | Where-Object { $_.Name -ieq $part } | Select-Object -First 1 }; " +
                "  if (-not $nxt) { throw ('Could not open MTP folder: ' + $part) }; " +
                "  $cur = $nxt.GetFolder; " +
                "}; " +
                "$cur.CopyHere($env:ARC_SRC, 1040); Start-Sleep -Seconds 2;";

            ProcessStartInfo psi = new ProcessStartInfo("powershell.exe", "-NoProfile -ExecutionPolicy Bypass -Command \"" + ps.Replace("\"", "\\\"") + "\"")
            { UseShellExecute = false, CreateNoWindow = true, RedirectStandardError = true };
            psi.EnvironmentVariables["ARC_SRC"] = localFile;
            psi.EnvironmentVariables["ARC_STOR"] = storageName;
            psi.EnvironmentVariables["ARC_REL"] = rel;
            using (Process pr = Process.Start(psi))
            {
                string err = pr.StandardError.ReadToEnd();
                pr.WaitForExit();
                if (pr.ExitCode != 0) throw new Exception(string.IsNullOrWhiteSpace(err) ? "MTP copy failed." : err.Trim());
            }
        }

        private void LoadWallpaperSource(string path)
        {
            try
            {
                if (_wpOriginal != null) _wpOriginal.Dispose();
                using (Image raw = Image.FromFile(path))
                {
                    Bitmap cropped = new Bitmap(640, 480, PixelFormat.Format24bppRgb);
                    using (Graphics g = Graphics.FromImage(cropped))
                    {
                        g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                        double srcR = (double)raw.Width / raw.Height;
                        double dstR = 640.0 / 480.0;
                        Rectangle srcRect;
                        if (srcR > dstR)
                        {
                            int nw = (int)(raw.Height * dstR);
                            srcRect = new Rectangle((raw.Width - nw) / 2, 0, nw, raw.Height);
                        }
                        else
                        {
                            int nh = (int)(raw.Width / dstR);
                            srcRect = new Rectangle(0, (raw.Height - nh) / 2, raw.Width, nh);
                        }
                        g.DrawImage(raw, new Rectangle(0, 0, 640, 480), srcRect, GraphicsUnit.Pixel);
                    }
                    _wpOriginal = cropped;
                }
                _wpSrcPath = path;
                RenderWallpaperPreview();
                _wpStatusLbl.Text = "Loaded: " + Path.GetFileName(path) + "  (cropped to 640x480)";
            }
            catch (Exception ex)
            {
                _wpStatusLbl.Text = "Could not load image: " + ex.Message;
            }
        }

        private void RenderWallpaperPreview()
        {
            if (_wpOriginal == null) return;
            Bitmap work = new Bitmap(_wpOriginal);
            int blurPasses = _wpBlurBar.Value;
            if (blurPasses > 0)
            {
                // Fast downscale-upscale soft blur (pure managed GDI+, instant!)
                int dw = Math.Max(40, 640 / (1 + blurPasses * 2));
                int dh = Math.Max(30, 480 / (1 + blurPasses * 2));
                using (Bitmap small = new Bitmap(dw, dh))
                {
                    using (Graphics gs = Graphics.FromImage(small))
                    {
                        gs.InterpolationMode = InterpolationMode.HighQualityBilinear;
                        gs.DrawImage(work, 0, 0, dw, dh);
                    }
                    using (Graphics gb = Graphics.FromImage(work))
                    {
                        gb.InterpolationMode = InterpolationMode.HighQualityBicubic;
                        gb.DrawImage(small, 0, 0, 640, 480);
                    }
                }
            }
            int dimPct = _wpDimBar.Value;
            if (dimPct > 0)
            {
                int alpha = Math.Min(200, (int)(dimPct * 2.55));
                using (Graphics gd = Graphics.FromImage(work))
                using (Brush b = new SolidBrush(Color.FromArgb(alpha, 0, 0, 0)))
                    gd.FillRectangle(b, 0, 0, 640, 480);
            }
            if (_wpPreview != null) _wpPreview.Dispose();
            _wpPreview = work;
            _wpPic.Image = _wpPreview;
        }

        private void SaveJpeg92(Bitmap bmp, string path)
        {
            ImageCodecInfo jpgEnc = null;
            foreach (ImageCodecInfo c in ImageCodecInfo.GetImageEncoders())
                if (c.MimeType == "image/jpeg") { jpgEnc = c; break; }
            if (jpgEnc == null) { bmp.Save(path, ImageFormat.Jpeg); return; }
            EncoderParameters eps = new EncoderParameters(1);
            eps.Param[0] = new EncoderParameter(Encoder.Quality, 92L);
            bmp.Save(path, jpgEnc, eps);
        }

        private void SaveWallpaperLocal()
        {
            if (_wpPreview == null) { MessageBox.Show("Pick a photo first.", "No Photo", MessageBoxButtons.OK, MessageBoxIcon.Information); return; }
            using (SaveFileDialog sfd = new SaveFileDialog { Filter = "JPEG Image|*.jpg", FileName = Path.GetFileNameWithoutExtension(_wpSrcPath) + "_arcadia_wp.jpg" })
            {
                if (sfd.ShowDialog() == DialogResult.OK)
                {
                    SaveJpeg92(_wpPreview, sfd.FileName);
                    _wpStatusLbl.Text = "Saved: " + sfd.FileName;
                    Log("[Wallpaper] Saved " + sfd.FileName);
                }
            }
        }

        private void SendWallpaperToSd()
        {
            if (_wpPreview == null) { MessageBox.Show("Pick a photo first.", "No Photo", MessageBoxButtons.OK, MessageBoxIcon.Information); return; }
            if (string.IsNullOrEmpty(_detectedSdRoot))
            {
                MessageBox.Show("Mount your SD card with [Open Card (Mount)] on the ACTIONS tab first.\r\n\r\n(The SD card pictures\\ folder is read-only over USB MTP, so use a card reader or click SAVE JPG.)", "SD Card Required", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            try
            {
                string cardRoot = Directory.GetParent(Directory.GetParent(_detectedSdRoot).FullName).FullName;
                string wpDir = Path.Combine(cardRoot, "pictures", "Wallpapers");
                Directory.CreateDirectory(wpDir);
                string fname = Path.GetFileNameWithoutExtension(_wpSrcPath) + "_arcadia_wp.jpg";
                string full = Path.Combine(wpDir, fname);
                SaveJpeg92(_wpPreview, full);
                _wpStatusLbl.Text = "Sent to SD:\\pictures\\Wallpapers\\" + fname + "\r\nSelect it in Settings > Wallpaper > Pick Media!";
                Log("[Wallpaper] Installed to " + full);
            }
            catch (Exception ex)
            {
                _wpStatusLbl.Text = "Error: " + ex.Message;
            }
        }

        private Panel BuildSavesPage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };
            Panel top = new Panel { Dock = DockStyle.Top, Height = 56, Padding = new Padding(2, 0, 2, 6) };
            _savesSummaryLbl = new Label
            {
                Location = new Point(4, 6), Size = new Size(495, 22),
                Font = new Font("Segoe UI", 9.2f, FontStyle.Bold),
                UseMnemonic = false,
                Text = "Last Played: -   |   Total Playtime: 0m   |   Save Slots: 0"
            };
            _savesTargetLbl = new Label
            {
                Location = new Point(4, 28), Size = new Size(495, 20),
                Font = new Font("Segoe UI", 8.2f, FontStyle.Bold),
                UseMnemonic = false,
                Text = "Source: Click REFRESH to scan SD card or USB MTP (Arcadia OS)"
            };
            _savesRefreshBtn = new NeoButton { Text = "REFRESH (SD/USB)", Size = new Size(146, 38), Location = new Point(506, 6), ShadowOffset = 3 };
            _savesRefreshBtn.Click += (s, e) => RefreshSavesAsync();
            _savesPushBtn = new NeoButton { Text = "SYNC TO DEVICE", Size = new Size(140, 38), Location = new Point(660, 6), ShadowOffset = 3 };
            _savesPushBtn.Click += (s, e) => PushStatsToDeviceAsync();
            _savesBackupBtn = new NeoButton { Text = "BACKUP SAVES", Size = new Size(134, 38), Location = new Point(808, 6), ShadowOffset = 3 };
            _savesBackupBtn.Click += (s, e) => BackupSavesToPc();
            top.Controls.AddRange(new Control[] { _savesSummaryLbl, _savesTargetLbl, _savesRefreshBtn, _savesPushBtn, _savesBackupBtn });

            TableLayoutPanel grid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, RowCount = 1 };
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 51f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 49f));

            _cardSavesPlay = new NeoCard { Dock = DockStyle.Fill, HeaderText = "01  PLAYTIME & QUICK RESUME", Margin = new Padding(2, 0, 6, 4) };
            _savesTimeList = new ListView
            {
                Location = new Point(14, 40), Size = new Size(444, 326),
                View = View.Details, FullRowSelect = true, GridLines = true, BorderStyle = BorderStyle.FixedSingle,
                Font = new Font("Segoe UI", 8.4f)
            };
            _savesTimeList.Columns.Add("Sys", 64);
            _savesTimeList.Columns.Add("Game", 220);
            _savesTimeList.Columns.Add("Playtime", 84);
            _savesTimeList.Columns.Add("Last", 56);

            _savesSetLastBtn = new NeoButton { Text = "SET AS LAST (Y)", Size = new Size(148, 36), Location = new Point(14, 376), ShadowOffset = 3 };
            _savesSetLastBtn.Click += (s, e) => SetSelectedAsLastGame();
            _savesEditBtn = new NeoButton { Text = "EDIT MINUTES", Size = new Size(138, 36), Location = new Point(170, 376), ShadowOffset = 3 };
            _savesEditBtn.Click += (s, e) => EditSelectedPlaytime();
            _savesResetBtn = new NeoButton { Text = "RESET TIME", Size = new Size(130, 36), Location = new Point(316, 376), ShadowOffset = 3 };
            _savesResetBtn.Click += (s, e) => ResetSelectedPlaytime();
            _cardSavesPlay.Controls.AddRange(new Control[] { _savesTimeList, _savesSetLastBtn, _savesEditBtn, _savesResetBtn });

            _cardSavesSlots = new NeoCard { Dock = DockStyle.Fill, HeaderText = "02  SAVE-STATE SLOTS (1-3)", Margin = new Padding(6, 0, 2, 4) };
            _savesSlotList = new ListView
            {
                Location = new Point(14, 40), Size = new Size(424, 198),
                View = View.Details, FullRowSelect = true, GridLines = true, BorderStyle = BorderStyle.FixedSingle,
                Font = new Font("Segoe UI", 8.4f)
            };
            _savesSlotList.Columns.Add("Sys", 58);
            _savesSlotList.Columns.Add("Game", 204);
            _savesSlotList.Columns.Add("Slot", 46);
            _savesSlotList.Columns.Add("Size", 60);
            _savesSlotList.Columns.Add("Shot", 40);
            _savesSlotList.SelectedIndexChanged += (s, e) => ShowSelectedSlotThumb();

            _savesThumbPic = new PictureBox
            {
                Location = new Point(14, 246), Size = new Size(160, 120),
                SizeMode = PictureBoxSizeMode.Zoom, BorderStyle = BorderStyle.FixedSingle
            };
            _savesStatusLbl = new Label
            {
                Location = new Point(186, 248), Size = new Size(252, 118),
                Font = new Font("Segoe UI", 8.4f),
                Text = "Select a save slot to preview its screenshot.\r\n\r\nChanges sync via Games\\arcadia_stats.txt and Games\\states\\ on SD card or USB MTP."
            };

            _savesImportBtn = new NeoButton { Text = "IMPORT SAVE", Size = new Size(136, 36), Location = new Point(14, 376), ShadowOffset = 3 };
            _savesImportBtn.Click += (s, e) => ImportSaveToSlot();
            _savesExportBtn = new NeoButton { Text = "EXPORT SLOT", Size = new Size(136, 36), Location = new Point(158, 376), ShadowOffset = 3 };
            _savesExportBtn.Click += (s, e) => ExportSelectedSlot();
            _savesDelSlotBtn = new NeoButton { Text = "CLEAR SLOT", Size = new Size(134, 36), Location = new Point(302, 376), ShadowOffset = 3 };
            _savesDelSlotBtn.Click += (s, e) => ClearSelectedSlot();
            _cardSavesSlots.Controls.AddRange(new Control[] { _savesSlotList, _savesThumbPic, _savesStatusLbl, _savesImportBtn, _savesExportBtn, _savesDelSlotBtn });

            grid.Controls.Add(_cardSavesPlay, 0, 0);
            grid.Controls.Add(_cardSavesSlots, 1, 0);
            p.Controls.Add(grid);
            p.Controls.Add(top);
            return p;
        }

        private static string FormatPlaytime(uint sec)
        {
            if (sec == 0) return "0m";
            if (sec < 60) return "< 1m";
            if (sec < 3600) return (sec / 60) + "m";
            return (sec / 3600) + "h " + ((sec % 3600) / 60) + "m";
        }

        private void RefreshSavesAsync()
        {
            if (_savesRefreshBtn == null) return;
            _savesRefreshBtn.Enabled = false;
            _savesStatusLbl.Text = "Scanning SD card and USB MTP...";
            Task.Run(() =>
            {
                // Detect SD card or USB MTP synchronously inside background task
                string sdRoot = "";
                try
                {
                    foreach (DriveInfo d in DriveInfo.GetDrives())
                    {
                        if (!d.IsReady) continue;
                        string g = Path.Combine(d.RootDirectory.FullName, "nzeus", "games");
                        if (Directory.Exists(g)) { sdRoot = g; break; }
                    }
                }
                catch { }
                bool mtp = false;
                if (string.IsNullOrEmpty(sdRoot))
                {
                    try
                    {
                        Type st = Type.GetTypeFromProgID("Shell.Application");
                        if (st != null)
                        {
                            object sh = Activator.CreateInstance(st);
                            dynamic pc = st.InvokeMember("NameSpace", System.Reflection.BindingFlags.InvokeMethod, null, sh, new object[] { 17 });
                            foreach (dynamic item in pc.Items())
                            {
                                string nm = ""; try { nm = (string)item.Name; } catch { }
                                if (!string.IsNullOrEmpty(nm) && nm.IndexOf("Arcadia", StringComparison.OrdinalIgnoreCase) >= 0) { mtp = true; break; }
                            }
                        }
                    }
                    catch { }
                }
                _detectedSdRoot = sdRoot;
                _detectedMtp = mtp;

                string statsText = "";
                string sourceLbl = "Not connected (plug in SD card or USB-C OTG)";
                var tRows = new List<StatTimeRow>();
                var sRows = new List<StatSlotRow>();
                string lastGame = "";
                int activeSlot = 1;
                string cacheDir = Path.Combine(Path.GetTempPath(), "arcadia_mtp_saves");
                _savesMtpCacheDir = cacheDir;

                if (!string.IsNullOrEmpty(sdRoot))
                {
                    sourceLbl = "SD Card: " + sdRoot;
                    string sp = Path.Combine(sdRoot, "arcadia_stats.txt");
                    if (File.Exists(sp)) statsText = File.ReadAllText(sp, System.Text.Encoding.UTF8);
                    ParseStatsText(statsText, tRows, sRows, ref lastGame, ref activeSlot);
                    ScanLocalSlotsDir(Path.Combine(sdRoot, "states"), sRows);
                }
                else if (mtp)
                {
                    sourceLbl = "USB MTP: Arcadia OS\\Games";
                    try
                    {
                        if (Directory.Exists(cacheDir)) Directory.Delete(cacheDir, true);
                        Directory.CreateDirectory(cacheDir);
                        PullStatsAndThumbsFromMtp(cacheDir);
                        string sp = Path.Combine(cacheDir, "arcadia_stats.txt");
                        if (File.Exists(sp)) statsText = File.ReadAllText(sp, System.Text.Encoding.UTF8);
                        ParseStatsText(statsText, tRows, sRows, ref lastGame, ref activeSlot);
                        foreach (var sr in sRows)
                        {
                            string td = Path.Combine(cacheDir, "states", sr.Sys, sr.Stem, "slot" + sr.Slot);
                            if (Directory.Exists(td)) { sr.LocalDir = td; if (File.Exists(Path.Combine(td, "thumb.png"))) sr.HasThumb = true; }
                        }
                        string mf = Path.Combine(cacheDir, "mtp_slots.txt");
                        if (File.Exists(mf))
                        {
                            foreach (string ln in File.ReadAllLines(mf, System.Text.Encoding.UTF8))
                            {
                                string[] p = ln.Trim().Split('|');
                                if (p.Length < 5) continue;
                                int sl; uint by;
                                if (!int.TryParse(p[2], out sl) || sl < 1 || sl > 3) continue;
                                uint.TryParse(p[3], out by);
                                bool ht = (p[4] == "1");
                                if (by == 0 && !ht) continue;
                                string td = Path.Combine(cacheDir, "states", p[0], p[1], "slot" + sl);
                                var ex = sRows.Find(r => r.Sys.Equals(p[0], StringComparison.OrdinalIgnoreCase) && r.Stem.Equals(p[1], StringComparison.OrdinalIgnoreCase) && r.Slot == sl);
                                if (ex != null) { if (by > 0) ex.Bytes = by; ex.HasThumb = ex.HasThumb || ht; if (Directory.Exists(td)) ex.LocalDir = td; }
                                else sRows.Add(new StatSlotRow { Sys = p[0], Stem = p[1], Slot = sl, Bytes = by, HasThumb = ht, LocalDir = Directory.Exists(td) ? td : "" });
                            }
                        }
                    }
                    catch (Exception ex) { sourceLbl = "USB MTP read error: " + ex.Message; }
                }

                BeginInvoke(new Action(() =>
                {
                    _savesRefreshBtn.Enabled = true;
                    _statRows = tRows;
                    _slotRows = sRows;
                    _statLastGamePath = lastGame;
                    _statActiveSlot = activeSlot;
                    _savesTargetLbl.Text = "Source: " + sourceLbl;
                    RenderSavesLists();
                    _savesStatusLbl.Text = string.IsNullOrEmpty(sdRoot) && !mtp
                        ? "Plug in your SD card (Open Card) or powered-on console via USB-C OTG, then click REFRESH."
                        : "Loaded " + tRows.Count + " game stat(s) and " + sRows.Count + " save slot(s).\r\n\r\nEdit playtime or Last Game and click SYNC TO DEVICE to push back over SD or USB.";
                }));
            });
        }

        private static void PullStatsAndThumbsFromMtp(string cacheDir)
        {
            string ps =
                "$sh = New-Object -ComObject Shell.Application; " +
                "$pc = $sh.NameSpace(17); " +
                "$dev = $pc.Items() | Where-Object { $_.Name -like '*Arcadia*' } | Select-Object -First 1; " +
                "if (-not $dev) { exit 1 }; " +
                "$games = $dev.GetFolder.Items() | Where-Object { $_.Name -eq 'Games' } | Select-Object -First 1; " +
                "if (-not $games) { exit 2 }; " +
                "$dest = $sh.NameSpace($env:ARC_CACHE); " +
                "$sf = $games.GetFolder.Items() | Where-Object { $_.Name -ieq 'arcadia_stats.txt' } | Select-Object -First 1; " +
                "if ($sf) { $dest.CopyHere($sf, 1044); Start-Sleep -Milliseconds 350 }; " +
                "$st = $games.GetFolder.Items() | Where-Object { $_.Name -ieq 'states' } | Select-Object -First 1; " +
                "if (-not $st) { exit 0 }; " +
                "$lines = New-Object System.Collections.Generic.List[string]; " +
                "foreach ($sys in $st.GetFolder.Items()) { if (-not $sys.IsFolder) { continue }; " +
                "  foreach ($gm in $sys.GetFolder.Items()) { if (-not $gm.IsFolder) { continue }; " +
                "    foreach ($sl in $gm.GetFolder.Items()) { if (-not $sl.IsFolder) { continue }; " +
                "      if ($sl.Name -notmatch '^slot([1-3])$') { continue }; $sn = $matches[1]; $bytes = 0; $ht = 0; " +
                "      foreach ($it in $sl.GetFolder.Items()) { " +
                "        if ($it.Name -ieq 'thumb.png') { $ht = 1; $out = Join-Path $env:ARC_CACHE ('states\\' + $sys.Name + '\\' + $gm.Name + '\\' + $sl.Name); " +
                "          New-Item -ItemType Directory -Force -Path $out | Out-Null; $d2 = $sh.NameSpace($out); $d2.CopyHere($it, 1044); Start-Sleep -Milliseconds 120 } " +
                "        elseif ($it.Name -ine 'IMPORTED') { $sz = 0; try { $sz = [int64]$it.Size } catch {}; $bytes += $sz } " +
                "      }; " +
                "      $lines.Add($sys.Name + '|' + $gm.Name + '|' + $sn + '|' + $bytes + '|' + $ht) " +
                "    } } }; " +
                "if ($lines.Count -gt 0) { [System.IO.File]::WriteAllLines((Join-Path $env:ARC_CACHE 'mtp_slots.txt'), $lines, [System.Text.Encoding]::UTF8) };";
            ProcessStartInfo psi = new ProcessStartInfo("powershell.exe", "-NoProfile -ExecutionPolicy Bypass -Command \"" + ps.Replace("\"", "\\\"") + "\"")
            { UseShellExecute = false, CreateNoWindow = true };
            psi.EnvironmentVariables["ARC_CACHE"] = cacheDir;
            using (Process pr = Process.Start(psi)) { pr.WaitForExit(25000); }
        }

        private static void ParseStatsText(string txt, List<StatTimeRow> tRows, List<StatSlotRow> sRows, ref string lastGame, ref int activeSlot)
        {
            if (string.IsNullOrEmpty(txt)) return;
            foreach (string raw in txt.Split('\n'))
            {
                string ln = raw.Trim();
                if (ln.Length == 0 || ln.StartsWith("#")) continue;
                if (ln.StartsWith("ACTIVE_SLOT|")) { int v; if (int.TryParse(ln.Substring(12), out v) && v >= 1 && v <= 3) activeSlot = v; }
                else if (ln.StartsWith("LAST_GAME|")) lastGame = ln.Substring(10);
                else if (ln.StartsWith("TIME|"))
                {
                    string[] p = ln.Split('|');
                    if (p.Length >= 5) { uint sec; uint.TryParse(p[3], out sec); tRows.Add(new StatTimeRow { Sys = p[1], Stem = p[2], Seconds = sec, FullPath = p[4] }); }
                }
                else if (ln.StartsWith("SLOT|"))
                {
                    string[] p = ln.Split('|');
                    if (p.Length >= 6)
                    {
                        int sl = 1; int.TryParse(p[3], out sl);
                        uint by = 0; uint.TryParse(p[4], out by);
                        sRows.Add(new StatSlotRow { Sys = p[1], Stem = p[2], Slot = sl, Bytes = by, HasThumb = (p[5] == "1") });
                    }
                }
            }
        }

        private static void ScanLocalSlotsDir(string statesDir, List<StatSlotRow> sRows)
        {
            if (!Directory.Exists(statesDir)) return;
            foreach (string sysDir in Directory.GetDirectories(statesDir))
            {
                string sys = Path.GetFileName(sysDir);
                foreach (string gmDir in Directory.GetDirectories(sysDir))
                {
                    string stem = Path.GetFileName(gmDir);
                    foreach (string slDir in Directory.GetDirectories(gmDir))
                    {
                        string slName = Path.GetFileName(slDir);
                        if (!slName.StartsWith("slot", StringComparison.OrdinalIgnoreCase)) continue;
                        int sl; if (!int.TryParse(slName.Substring(4), out sl) || sl < 1 || sl > 3) continue;
                        uint bytes = 0; bool ht = false;
                        foreach (string f in Directory.GetFiles(slDir))
                        {
                            string fn = Path.GetFileName(f);
                            if (fn.Equals("thumb.png", StringComparison.OrdinalIgnoreCase)) { ht = true; continue; }
                            if (fn.Equals("IMPORTED", StringComparison.OrdinalIgnoreCase)) continue;
                            bytes += (uint)new FileInfo(f).Length;
                        }
                        if (bytes == 0 && !ht) continue;
                        var ex = sRows.Find(r => r.Sys.Equals(sys, StringComparison.OrdinalIgnoreCase) && r.Stem.Equals(stem, StringComparison.OrdinalIgnoreCase) && r.Slot == sl);
                        if (ex != null) { ex.Bytes = bytes; ex.HasThumb = ht; ex.LocalDir = slDir; }
                        else sRows.Add(new StatSlotRow { Sys = sys, Stem = stem, Slot = sl, Bytes = bytes, HasThumb = ht, LocalDir = slDir });
                    }
                }
            }
        }

        private void RenderSavesLists()
        {
            _savesTimeList.Items.Clear();
            uint totalSec = 0;
            string lastName = "-";
            foreach (var r in _statRows)
            {
                totalSec += r.Seconds;
                bool isLast = !string.IsNullOrEmpty(_statLastGamePath) && r.FullPath.Equals(_statLastGamePath, StringComparison.OrdinalIgnoreCase);
                if (isLast) lastName = r.Stem;
                var lvi = new ListViewItem(r.Sys.ToUpperInvariant());
                lvi.SubItems.Add(r.Stem);
                lvi.SubItems.Add(FormatPlaytime(r.Seconds));
                lvi.SubItems.Add(isLast ? "YES" : "");
                _savesTimeList.Items.Add(lvi);
            }
            _savesSlotList.Items.Clear();
            foreach (var s in _slotRows)
            {
                var lvi = new ListViewItem(s.Sys.ToUpperInvariant());
                lvi.SubItems.Add(s.Stem);
                lvi.SubItems.Add("S" + s.Slot);
                lvi.SubItems.Add((s.Bytes / 1024 + 1) + "K");
                lvi.SubItems.Add(s.HasThumb ? "YES" : "-");
                _savesSlotList.Items.Add(lvi);
            }
            if (lastName.Length > 26) lastName = lastName.Substring(0, 25) + "...";
            _savesSummaryLbl.Text = "Last: " + lastName + "   |   Total: " + FormatPlaytime(totalSec) + "   |   Slots: " + _slotRows.Count;
        }

        private void ShowSelectedSlotThumb()
        {
            if (_savesThumbPic.Image != null) { _savesThumbPic.Image.Dispose(); _savesThumbPic.Image = null; }
            if (_savesSlotList.SelectedIndices.Count == 0) return;
            var s = _slotRows[_savesSlotList.SelectedIndices[0]];
            string tp = string.IsNullOrEmpty(s.LocalDir) ? "" : Path.Combine(s.LocalDir, "thumb.png");
            if (!string.IsNullOrEmpty(tp) && File.Exists(tp))
            {
                try { using (Image img = Image.FromFile(tp)) _savesThumbPic.Image = new Bitmap(img); } catch { }
            }
            _savesStatusLbl.Text = "System: " + s.Sys.ToUpperInvariant() + "\r\nGame: " + s.Stem + "\r\nSlot: " + s.Slot + "  (" + (s.Bytes / 1024 + 1) + " KB)\r\nScreenshot: " + (s.HasThumb ? "Available" : "None yet");
        }

        private string BuildStatsTxtForPush()
        {
            var sb = new System.Text.StringBuilder();
            sb.AppendLine("# Project Arcadia Stats & Save Slots (updated by Manager)");
            sb.AppendLine("UPDATED_BY|MANAGER");
            sb.AppendLine("ACTIVE_SLOT|" + _statActiveSlot);
            if (!string.IsNullOrEmpty(_statLastGamePath)) sb.AppendLine("LAST_GAME|" + _statLastGamePath);
            foreach (var r in _statRows) sb.AppendLine("TIME|" + r.Sys + "|" + r.Stem + "|" + r.Seconds + "|" + r.FullPath);
            foreach (var s in _slotRows) sb.AppendLine("SLOT|" + s.Sys + "|" + s.Stem + "|" + s.Slot + "|" + s.Bytes + "|" + (s.HasThumb ? "1" : "0"));
            return sb.ToString();
        }

        private void PushStatsToDeviceAsync()
        {
            if (string.IsNullOrEmpty(_detectedSdRoot) && !_detectedMtp)
            {
                MessageBox.Show("Connect your SD card (Open Card) or console via USB-C OTG first.", "No Device", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            string payload = BuildStatsTxtForPush();
            _savesPushBtn.Enabled = false;
            Task.Run(() =>
            {
                try
                {
                    if (!string.IsNullOrEmpty(_detectedSdRoot))
                    {
                        File.WriteAllText(Path.Combine(_detectedSdRoot, "arcadia_stats.txt"), payload, System.Text.Encoding.UTF8);
                    }
                    else
                    {
                        string tmp = Path.Combine(Path.GetTempPath(), "arcadia_stats.txt");
                        File.WriteAllText(tmp, payload, System.Text.Encoding.UTF8);
                        CopyFileToMtpStorage(tmp, "Games", "");
                    }
                    BeginInvoke(new Action(() =>
                    {
                        _savesPushBtn.Enabled = true;
                        _savesStatusLbl.Text = "Synced arcadia_stats.txt to device!\r\nRestart UI or reboot console to apply playtime & Last Game updates.";
                        Log("[Saves] Synced arcadia_stats.txt to " + (!string.IsNullOrEmpty(_detectedSdRoot) ? "SD card" : "USB MTP"));
                    }));
                }
                catch (Exception ex)
                {
                    BeginInvoke(new Action(() => { _savesPushBtn.Enabled = true; _savesStatusLbl.Text = "Sync error: " + ex.Message; }));
                }
            });
        }

        private void SetSelectedAsLastGame()
        {
            if (_savesTimeList.SelectedIndices.Count == 0) return;
            var r = _statRows[_savesTimeList.SelectedIndices[0]];
            _statLastGamePath = r.FullPath;
            RenderSavesLists();
            _savesStatusLbl.Text = "Quick Resume (Y) set to:\r\n" + r.Stem + "\r\n\r\nClick [SYNC TO DEVICE] to apply.";
        }

        private void EditSelectedPlaytime()
        {
            if (_savesTimeList.SelectedIndices.Count == 0) return;
            var r = _statRows[_savesTimeList.SelectedIndices[0]];
            using (Form dlg = new Form { Text = "Edit Playtime (Minutes)", Size = new Size(310, 145), StartPosition = FormStartPosition.CenterParent, FormBorderStyle = FormBorderStyle.FixedDialog, MaximizeBox = false, MinimizeBox = false })
            {
                NumericUpDown num = new NumericUpDown { Location = new Point(16, 20), Size = new Size(260, 26), Maximum = 60000, Value = Math.Min(60000, r.Seconds / 60) };
                Button ok = new Button { Text = "Save", DialogResult = DialogResult.OK, Location = new Point(116, 62), Size = new Size(76, 30) };
                Button cn = new Button { Text = "Cancel", DialogResult = DialogResult.Cancel, Location = new Point(200, 62), Size = new Size(76, 30) };
                dlg.Controls.AddRange(new Control[] { num, ok, cn });
                dlg.AcceptButton = ok; dlg.CancelButton = cn;
                if (dlg.ShowDialog(this) == DialogResult.OK)
                {
                    r.Seconds = (uint)num.Value * 60u;
                    RenderSavesLists();
                    _savesStatusLbl.Text = "Updated playtime locally.\r\nClick [SYNC TO DEVICE] to push.";
                }
            }
        }

        private void ResetSelectedPlaytime()
        {
            if (_savesTimeList.SelectedIndices.Count == 0) return;
            _statRows[_savesTimeList.SelectedIndices[0]].Seconds = 0;
            RenderSavesLists();
            _savesStatusLbl.Text = "Playtime reset locally.\r\nClick [SYNC TO DEVICE] to push.";
        }

        private void ImportSaveToSlot()
        {
            if (string.IsNullOrEmpty(_detectedSdRoot) && !_detectedMtp)
            {
                MessageBox.Show("Connect your SD card or USB-C OTG device first.", "No Device", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            string sys = "", stem = ""; int slot = 1;
            if (_savesSlotList.SelectedIndices.Count > 0)
            {
                var sr = _slotRows[_savesSlotList.SelectedIndices[0]]; sys = sr.Sys; stem = sr.Stem; slot = sr.Slot;
            }
            else if (_savesTimeList.SelectedIndices.Count > 0)
            {
                var tr = _statRows[_savesTimeList.SelectedIndices[0]]; sys = tr.Sys; stem = tr.Stem;
                using (Form sd = new Form { Text = "Choose Save Slot (1-3)", Size = new Size(280, 138), StartPosition = FormStartPosition.CenterParent, FormBorderStyle = FormBorderStyle.FixedDialog, MaximizeBox = false, MinimizeBox = false })
                {
                    NumericUpDown sn = new NumericUpDown { Location = new Point(16, 18), Size = new Size(230, 26), Minimum = 1, Maximum = 3, Value = 1 };
                    Button ok = new Button { Text = "Choose", DialogResult = DialogResult.OK, Location = new Point(92, 56), Size = new Size(74, 30) };
                    Button cn = new Button { Text = "Cancel", DialogResult = DialogResult.Cancel, Location = new Point(172, 56), Size = new Size(74, 30) };
                    sd.Controls.AddRange(new Control[] { sn, ok, cn }); sd.AcceptButton = ok; sd.CancelButton = cn;
                    if (sd.ShowDialog(this) != DialogResult.OK) return;
                    slot = (int)sn.Value;
                }
            }
            else { MessageBox.Show("Select a game or save slot first.", "Select Target", MessageBoxButtons.OK, MessageBoxIcon.Information); return; }

            using (OpenFileDialog ofd = new OpenFileDialog { Filter = "Save / State Files|*.sav;*.srm;*.state;*.state*;*.png|All Files|*.*" })
            {
                if (ofd.ShowDialog() != DialogResult.OK) return;
                string rel = "states\\" + sys + "\\" + stem + "\\slot" + slot;
                try
                {
                    if (!string.IsNullOrEmpty(_detectedSdRoot))
                    {
                        string dst = Path.Combine(_detectedSdRoot, rel);
                        Directory.CreateDirectory(dst);
                        File.Copy(ofd.FileName, Path.Combine(dst, Path.GetFileName(ofd.FileName)), true);
                        File.WriteAllText(Path.Combine(dst, "IMPORTED"), "1");
                    }
                    else
                    {
                        CopyFileToMtpStorage(ofd.FileName, "Games", rel);
                        string imp = Path.Combine(Path.GetTempPath(), "IMPORTED");
                        File.WriteAllText(imp, "1");
                        CopyFileToMtpStorage(imp, "Games", rel);
                    }
                    Log("[Saves] Imported " + Path.GetFileName(ofd.FileName) + " -> " + rel);
                    RefreshSavesAsync();
                }
                catch (Exception ex) { _savesStatusLbl.Text = "Import failed: " + ex.Message; }
            }
        }

        private void ExportSelectedSlot()
        {
            if (_savesSlotList.SelectedIndices.Count == 0) return;
            var s = _slotRows[_savesSlotList.SelectedIndices[0]];
            if (string.IsNullOrEmpty(s.LocalDir) || !Directory.Exists(s.LocalDir))
            {
                MessageBox.Show("Full save export is available directly via SD card (Open Card).", "SD Card Required", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            using (FolderBrowserDialog fbd = new FolderBrowserDialog())
            {
                if (fbd.ShowDialog() != DialogResult.OK) return;
                string dst = Path.Combine(fbd.SelectedPath, s.Sys + "_" + s.Stem + "_slot" + s.Slot);
                Directory.CreateDirectory(dst);
                foreach (string f in Directory.GetFiles(s.LocalDir)) File.Copy(f, Path.Combine(dst, Path.GetFileName(f)), true);
                _savesStatusLbl.Text = "Exported to:\r\n" + dst;
                Log("[Saves] Exported " + dst);
            }
        }

        private void ClearSelectedSlot()
        {
            if (_savesSlotList.SelectedIndices.Count == 0) return;
            var s = _slotRows[_savesSlotList.SelectedIndices[0]];
            if (!string.IsNullOrEmpty(_detectedSdRoot) && Directory.Exists(s.LocalDir))
            {
                try { Directory.Delete(s.LocalDir, true); Log("[Saves] Cleared slot " + s.Stem + " S" + s.Slot); RefreshSavesAsync(); }
                catch (Exception ex) { _savesStatusLbl.Text = "Delete failed: " + ex.Message; }
            }
            else
            {
                MessageBox.Show("To remove save files inside a slot safely, mount the SD card with [Open Card] on ACTIONS.", "SD Card Required", MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
        }

        private void BackupSavesToPc()
        {
            if (string.IsNullOrEmpty(_detectedSdRoot))
            {
                MessageBox.Show("Mount your SD card with [Open Card] on ACTIONS to back up all save slots + arcadia_stats.txt.", "SD Card Required", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            using (FolderBrowserDialog fbd = new FolderBrowserDialog())
            {
                if (fbd.ShowDialog() != DialogResult.OK) return;
                string dst = Path.Combine(fbd.SelectedPath, "Arcadia_Saves_" + DateTime.Now.ToString("yyyyMMdd_HHmm"));
                Directory.CreateDirectory(dst);
                string sp = Path.Combine(_detectedSdRoot, "arcadia_stats.txt");
                if (File.Exists(sp)) File.Copy(sp, Path.Combine(dst, "arcadia_stats.txt"), true);
                string statesSrc = Path.Combine(_detectedSdRoot, "states");
                int cnt = 0;
                if (Directory.Exists(statesSrc))
                {
                    foreach (string f in Directory.GetFiles(statesSrc, "*", SearchOption.AllDirectories))
                    {
                        string rel = f.Substring(statesSrc.Length + 1);
                        string target = Path.Combine(dst, "states", rel);
                        Directory.CreateDirectory(Path.GetDirectoryName(target));
                        File.Copy(f, target, true);
                        cnt++;
                    }
                }
                _savesStatusLbl.Text = "Backed up " + cnt + " save file(s) to:\r\n" + dst;
                Log("[Saves] Backed up " + cnt + " files -> " + dst);
            }
        }

        private Panel BuildCinemaPage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };
            TableLayoutPanel grid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, RowCount = 1 };
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));

            _cardCinGrab = new NeoCard { Dock = DockStyle.Fill, HeaderText = "VIDEO GRABBER  ->  ARCADIAFLIX (OFFLINE)", Margin = new Padding(2, 0, 8, 2) };
            _cinToolLbl = new Label { Location = new Point(16, 38), Size = new Size(420, 20), Font = new Font("Segoe UI", 8.0f, FontStyle.Bold), Text = "Checking yt-dlp & FFmpeg..." };

            Label uLbl = new Label { Text = "VIDEO LINK OR LOCAL FILE  (YouTube, HLS .m3u8, MP4, or pick file ->)", Location = new Point(16, 62), AutoSize = true, Font = new Font("Segoe UI", 7.5f, FontStyle.Bold) };
            _cinUrlBox = new TextBox { Location = new Point(16, 80), Size = new Size(336, 25), Font = new Font("Consolas", 8.8f) };
            NeoButton cinPickBtn = new NeoButton { Text = "PICK FILE", Location = new Point(358, 78), Size = new Size(78, 28), Font = new Font("Segoe UI", 7.4f, FontStyle.Bold), ShadowOffset = 2 };
            cinPickBtn.Click += (s, e) =>
            {
                using (OpenFileDialog ofd = new OpenFileDialog { Filter = "Videos|*.mp4;*.mkv;*.avi;*.mov;*.webm;*.m4v|All Files|*.*" })
                {
                    if (ofd.ShowDialog() != DialogResult.OK) return;
                    _cinUrlBox.Text = ofd.FileName;
                    if (string.IsNullOrWhiteSpace(_cinTitleBox.Text))
                        _cinTitleBox.Text = CleanCinemaTitle(Path.GetFileNameWithoutExtension(ofd.FileName));
                }
            };
            _cardCinGrab.Controls.Add(cinPickBtn);

            Label rLbl = new Label { Text = "OPTIONAL REFERER HEADER (for protected HLS/stream links)", Location = new Point(16, 110), AutoSize = true, Font = new Font("Segoe UI", 7.6f, FontStyle.Bold) };
            _cinRefBox = new TextBox { Location = new Point(16, 128), Size = new Size(420, 23), Font = new Font("Consolas", 8.4f) };

            Label kLbl = new Label { Text = "TYPE", Location = new Point(16, 158), AutoSize = true, Font = new Font("Segoe UI", 7.8f, FontStyle.Bold) };
            _cinKindBox = new ComboBox { Location = new Point(16, 176), Size = new Size(146, 25), DropDownStyle = ComboBoxStyle.DropDownList, Font = new Font("Segoe UI", 8.8f) };
            _cinKindBox.Items.AddRange(new object[] { "TV Show Episode", "Movie" });
            _cinKindBox.SelectedIndex = 0;

            Label tLbl = new Label { Text = "SHOW / MOVIE TITLE  (for IMDb poster & grouping)", Location = new Point(172, 158), AutoSize = true, Font = new Font("Segoe UI", 7.8f, FontStyle.Bold) };
            _cinTitleBox = new TextBox { Location = new Point(172, 176), Size = new Size(264, 25), Font = new Font("Segoe UI", 9.0f, FontStyle.Bold) };

            Label sLbl = new Label { Text = "SEASON", Location = new Point(16, 210), AutoSize = true, Font = new Font("Segoe UI", 7.8f, FontStyle.Bold) };
            _cinSeasonNum = new NumericUpDown { Location = new Point(16, 228), Size = new Size(72, 25), Minimum = 1, Maximum = 99, Value = 1 };
            Label eLbl = new Label { Text = "EPISODE", Location = new Point(98, 210), AutoSize = true, Font = new Font("Segoe UI", 7.8f, FontStyle.Bold) };
            _cinEpNum = new NumericUpDown { Location = new Point(98, 228), Size = new Size(72, 25), Minimum = 1, Maximum = 999, Value = 1 };
            Label etLbl = new Label { Text = "EPISODE TITLE (optional — auto-fetched from IMDb/Cinemeta)", Location = new Point(180, 210), AutoSize = true, Font = new Font("Segoe UI", 7.6f, FontStyle.Bold) };
            _cinEpTitleBox = new TextBox { Location = new Point(180, 228), Size = new Size(256, 25), Font = new Font("Segoe UI", 8.8f) };

            _cinFetchBtn = new NeoButton { Text = "FETCH IMDb POSTER & INFO", Location = new Point(16, 266), Size = new Size(204, 38) };
            _cinFetchBtn.Click += (s, e) => FetchCinemaMetadataAsync();
            _cinGrabBtn = new NeoButton { Text = "GRAB & COMPRESS (R36S)", Location = new Point(228, 266), Size = new Size(208, 38) };
            _cinGrabBtn.Click += (s, e) => GrabAndCompressCinemaAsync();

            _cinStatusLbl = new Label
            {
                Location = new Point(16, 316), Size = new Size(420, 118), Font = new Font("Segoe UI", 8.3f),
                Text = "Compresses to fast 480x360 MPEG-4 @ 24fps (550k) + MP3 64k 22kHz.\r\n" +
                       "Saved strictly under games\\cinema\\ (never appears in Media > Videos).\r\n" +
                       "No SD card plugged in? Staged in cinema-queue\\ until you click SYNC."
            };

            _cardCinGrab.Controls.AddRange(new Control[] { _cinToolLbl, uLbl, _cinUrlBox, rLbl, _cinRefBox, kLbl, _cinKindBox, tLbl, _cinTitleBox, sLbl, _cinSeasonNum, eLbl, _cinEpNum, etLbl, _cinEpTitleBox, _cinFetchBtn, _cinGrabBtn, _cinStatusLbl });

            _cardCinQueue = new NeoCard { Dock = DockStyle.Fill, HeaderText = "IMDb PREVIEW  &  OFFLINE QUEUE SYNC", Margin = new Padding(8, 0, 2, 2) };
            _cinPosterPic = new PictureBox { Location = new Point(16, 42), Size = new Size(104, 152), SizeMode = PictureBoxSizeMode.Zoom, BorderStyle = BorderStyle.FixedSingle };
            _cinMetaLbl = new Label { Location = new Point(132, 42), Size = new Size(302, 152), Font = new Font("Segoe UI", 8.3f), Text = "Enter a Show/Movie title and click [FETCH IMDb POSTER & INFO] to preview poster, rating, cast & synopsis (no API key needed)." };

            _cinTargetLbl = new Label { Location = new Point(16, 206), Size = new Size(418, 22), Font = new Font("Segoe UI", 8.0f, FontStyle.Bold), Text = "Staged on PC (cinema-queue\\). Sync deletes PC copies after transfer." };
            _cinQueueList = new ListBox { Location = new Point(16, 232), Size = new Size(418, 174), Font = new Font("Consolas", 8.6f) };

            _cinSyncBtn = new NeoButton { Text = "SYNC QUEUE -> SD / CONSOLE", Location = new Point(16, 416), Size = new Size(236, 42) };
            _cinSyncBtn.Click += (s, e) => SyncCinemaQueueAsync();
            _cinRefreshBtn = new NeoButton { Text = "REFRESH", Location = new Point(260, 416), Size = new Size(84, 42) };
            _cinRefreshBtn.Click += (s, e) => { DetectTargetAsync(); RefreshCinemaQueue(); };
            _cinDelBtn = new NeoButton { Text = "DELETE", Location = new Point(352, 416), Size = new Size(82, 42) };
            _cinDelBtn.Click += (s, e) => DeleteSelectedCinemaQueue();

            _cardCinQueue.Controls.AddRange(new Control[] { _cinPosterPic, _cinMetaLbl, _cinTargetLbl, _cinQueueList, _cinSyncBtn, _cinRefreshBtn, _cinDelBtn });

            grid.Controls.Add(_cardCinGrab, 0, 0);
            grid.Controls.Add(_cardCinQueue, 1, 0);
            p.Controls.Add(grid);
            return p;
        }

        private void DetectYtDlp()
        {
            string found = "";
            string local = Path.Combine(_exeDir, "yt-dlp.exe");
            if (File.Exists(local)) found = local;
            if (string.IsNullOrEmpty(found))
            {
                try
                {
                    var psi = new ProcessStartInfo("where.exe", "yt-dlp") { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true };
                    using (var pr = Process.Start(psi))
                    {
                        string o = pr.StandardOutput.ReadToEnd().Trim();
                        pr.WaitForExit(3000);
                        if (pr.ExitCode == 0 && !string.IsNullOrEmpty(o)) found = o.Split(new[] { '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries)[0].Trim();
                    }
                }
                catch { }
            }
            _ytDlpPath = found;
            if (_cinToolLbl != null)
            {
                string ff = !string.IsNullOrEmpty(_ffmpegPath) ? "OK" : "MISSING";
                string yd = !string.IsNullOrEmpty(_ytDlpPath) ? "OK" : "missing (direct/HLS only)";
                _cinToolLbl.Text = "FFmpeg: " + ff + "   |   yt-dlp: " + yd;
            }
        }

        private static string CleanCinemaTitle(string raw)
        {
            if (string.IsNullOrWhiteSpace(raw)) return "";
            string s = Regex.Replace(raw, @"\.(mp4|mkv|avi|mov|webm|m4v|ts)$", "", RegexOptions.IgnoreCase);
            s = Regex.Replace(s, @"(\[[^\]]*\]|\((?!(?:19|20)\d{2}\))[^)]*\))", " ");
            s = Regex.Replace(s, @"\bS\d{1,2}[\s._-]*E\d{1,3}\b.*$", "", RegexOptions.IgnoreCase);
            s = Regex.Replace(s, @"\b(2160p|1080p|720p|480p|4k|web-?dl|webrip|bluray|bdrip|x264|x265|hevc|aac|hdr|yify|rarbg)\b", " ", RegexOptions.IgnoreCase);
            s = s.Replace('.', ' ').Replace('_', ' ').Trim();
            s = Regex.Replace(s, @"\s+", " ");
            return s;
        }

        private static string SanitizeIniVal(string s)
        {
            if (string.IsNullOrEmpty(s)) return "";
            return s.Replace("\r", " ").Replace("\n", " ").Replace("\t", " ").Trim();
        }

        private void FetchCinemaMetadataAsync()
        {
            string q = CleanCinemaTitle(_cinTitleBox.Text);
            if (string.IsNullOrWhiteSpace(q))
            {
                MessageBox.Show("Enter a Show or Movie title first.", "Title Needed", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            bool isShow = (_cinKindBox.SelectedIndex == 0);
            int season = (int)_cinSeasonNum.Value;
            int ep = (int)_cinEpNum.Value;
            _cinFetchBtn.Enabled = false;
            _cinFetchBtn.Text = "FETCHING...";
            _cinMetaLbl.Text = "Looking up \"" + q + "\" on IMDb & Cinemeta (keyless)...";

            Task.Run(() =>
            {
                try
                {
                    // Keyless IMDb suggestion + Cinemeta lookup (same pipeline as PixelStreamer)
                    char first = 'a';
                    foreach (char c in q.ToLowerInvariant()) { if (char.IsLetterOrDigit(c)) { first = c; break; } }
                    string enc = Uri.EscapeDataString(q.ToLowerInvariant());
                    string suggJson = HttpGetTextWithCurlFallback("https://v3.sg.media-imdb.com/suggestion/" + first + "/" + enc + ".json", 10);
                    string imdbId = "", title = q, year = "", cast = "", posterUrl = "", backdropUrl = "", overview = "", rating = "", genres = "";
                    string epTitle = "", epOv = "", epDur = "";

                    if (!string.IsNullOrEmpty(suggJson))
                    {
                        Match idm = Regex.Match(suggJson, "\"id\"\\s*:\\s*\"(tt\\d+)\"");
                        if (idm.Success) imdbId = idm.Groups[1].Value;
                        Match lm = Regex.Match(suggJson, "\"l\"\\s*:\\s*\"([^\"]+)\"");
                        if (lm.Success) title = lm.Groups[1].Value;
                        Match ym = Regex.Match(suggJson, "\"y\"\\s*:\\s*(\\d{4})");
                        if (ym.Success) year = ym.Groups[1].Value;
                        Match sm = Regex.Match(suggJson, "\"s\"\\s*:\\s*\"([^\"]+)\"");
                        if (sm.Success) cast = sm.Groups[1].Value;
                        Match pm = Regex.Match(suggJson, "\"imageUrl\"\\s*:\\s*\"([^\"]+)\"");
                        if (pm.Success) posterUrl = Regex.Replace(pm.Groups[1].Value, @"\._V1_.*\.jpg$", "._V1_UX600_.jpg");
                    }

                    if (!string.IsNullOrEmpty(imdbId))
                    {
                        backdropUrl = "https://images.metahub.space/background/medium/" + imdbId + "/img";
                        if (string.IsNullOrEmpty(posterUrl)) posterUrl = "https://images.metahub.space/poster/medium/" + imdbId + "/img";
                        string cType = isShow ? "series" : "movie";
                        string cmJson = HttpGetTextWithCurlFallback("https://v3-cinemeta.strem.io/meta/" + cType + "/" + imdbId + ".json", 10);
                        if (!string.IsNullOrEmpty(cmJson))
                        {
                            string cn = ExtractJsonString(cmJson, "name"); if (!string.IsNullOrEmpty(cn)) title = cn;
                            string cr = ExtractJsonString(cmJson, "imdbRating"); if (!string.IsNullOrEmpty(cr)) rating = cr;
                            string cd = ExtractJsonString(cmJson, "description"); if (!string.IsNullOrEmpty(cd)) overview = cd;
                            string cri = ExtractJsonString(cmJson, "releaseInfo"); if (!string.IsNullOrEmpty(cri) && cri.Length >= 4) year = cri.Substring(0, 4);
                            Match gm = Regex.Match(cmJson, "\"genres\"\\s*:\\s*\\[([^\\]]+)\\]");
                            if (gm.Success)
                            {
                                var gList = new List<string>();
                                foreach (Match gi in Regex.Matches(gm.Groups[1].Value, "\"([^\"]+)\""))
                                    if (gList.Count < 3) gList.Add(gi.Groups[1].Value);
                                genres = string.Join(" · ", gList);
                            }
                            if (isShow)
                            {
                                Match em = Regex.Match(cmJson, "\"season\"\\s*:\\s*" + season + "\\s*,\\s*\"(?:number|episode)\"\\s*:\\s*" + ep + "[^\\}]*\"name\"\\s*:\\s*\"([^\"]*)\"", RegexOptions.IgnoreCase);
                                if (em.Success) epTitle = em.Groups[1].Value;
                                Match eov = Regex.Match(cmJson, "\"season\"\\s*:\\s*" + season + "\\s*,\\s*\"(?:number|episode)\"\\s*:\\s*" + ep + "[^\\}]*\"overview\"\\s*:\\s*\"([^\"]*)\"", RegexOptions.IgnoreCase);
                                if (eov.Success) epOv = eov.Groups[1].Value;
                                epDur = "S" + season + "E" + ep;
                            }
                        }
                    }

                    Image previewImg = null;
                    if (!string.IsNullOrEmpty(posterUrl))
                    {
                        try
                        {
                            using (WebClient wc = new WebClient())
                            {
                                wc.Headers.Add("User-Agent", "Mozilla/5.0");
                                byte[] bytes = wc.DownloadData(posterUrl);
                                using (var ms = new MemoryStream(bytes)) previewImg = Image.FromStream(ms);
                            }
                        }
                        catch { }
                    }

                    Invoke((Action)(() =>
                    {
                        _cinImdbId = imdbId; _cinYear = year; _cinRating = rating; _cinGenres = genres; _cinCast = cast; _cinOverview = overview;
                        _cinPosterUrl = posterUrl; _cinBackdropUrl = backdropUrl;
                        _cinEpTitleFetched = epTitle; _cinEpOverviewFetched = epOv; _cinEpDurFetched = epDur;
                        if (!string.IsNullOrEmpty(title)) _cinTitleBox.Text = title;
                        if (isShow && !string.IsNullOrEmpty(epTitle) && string.IsNullOrWhiteSpace(_cinEpTitleBox.Text)) _cinEpTitleBox.Text = epTitle;
                        if (_cinPosterPic.Image != null) _cinPosterPic.Image.Dispose();
                        _cinPosterPic.Image = previewImg;
                        _cinMetaLbl.Text = title + (string.IsNullOrEmpty(year) ? "" : " (" + year + ")") +
                            (string.IsNullOrEmpty(rating) ? "" : "\r\nIMDb: " + rating + " / 10") +
                            (string.IsNullOrEmpty(genres) ? "" : "\r\n" + genres) +
                            (string.IsNullOrEmpty(imdbId) ? "" : "\r\nID: " + imdbId) +
                            (string.IsNullOrEmpty(overview) ? "\r\n(No synopsis found)" : "\r\n\r\n" + (overview.Length > 190 ? overview.Substring(0, 190) + "..." : overview));
                        _cinFetchBtn.Enabled = true;
                        _cinFetchBtn.Text = "FETCH IMDb POSTER & INFO";
                        Log("[Cinema] Fetched IMDb metadata for " + title + (string.IsNullOrEmpty(imdbId) ? "" : " (" + imdbId + ")"));
                    }));
                }
                catch (Exception ex)
                {
                    Invoke((Action)(() =>
                    {
                        _cinFetchBtn.Enabled = true;
                        _cinFetchBtn.Text = "FETCH IMDb POSTER & INFO";
                        _cinMetaLbl.Text = "Lookup failed: " + ex.Message;
                    }));
                }
            });
        }

        private static void SaveResizedJpeg(string url, string outPath, int targetW, int targetH)
        {
            if (string.IsNullOrEmpty(url)) return;
            try
            {
                using (WebClient wc = new WebClient())
                {
                    wc.Headers.Add("User-Agent", "Mozilla/5.0");
                    byte[] data = wc.DownloadData(url);
                    using (var ms = new MemoryStream(data))
                    using (var src = Image.FromStream(ms))
                    using (var bmp = new Bitmap(targetW, targetH))
                    using (var g = Graphics.FromImage(bmp))
                    {
                        g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                        // Cover crop cleanly
                        double sr = (double)src.Width / src.Height;
                        double dr = (double)targetW / targetH;
                        Rectangle srcRect;
                        if (sr > dr)
                        {
                            int nw = (int)(src.Height * dr);
                            srcRect = new Rectangle((src.Width - nw) / 2, 0, nw, src.Height);
                        }
                        else
                        {
                            int nh = (int)(src.Width / dr);
                            srcRect = new Rectangle(0, (src.Height - nh) / 2, src.Width, nh);
                        }
                        g.DrawImage(src, new Rectangle(0, 0, targetW, targetH), srcRect, GraphicsUnit.Pixel);
                        bmp.Save(outPath, System.Drawing.Imaging.ImageFormat.Jpeg);
                    }
                }
            }
            catch { }
        }

        private string GetCinemaQueueRoot() { return Path.Combine(_exeDir, "cinema-queue"); }

        private void GrabAndCompressCinemaAsync()
        {
            string url = _cinUrlBox.Text.Trim();
            bool isLocalFile = File.Exists(url);
            if (!isLocalFile && !url.StartsWith("http://", StringComparison.OrdinalIgnoreCase) && !url.StartsWith("https://", StringComparison.OrdinalIgnoreCase))
            {
                MessageBox.Show("Paste a valid http:// or https:// DRM-free link, or click [PICK FILE] to import a local video.", "Link or File Required", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            if (string.IsNullOrEmpty(_ffmpegPath)) DetectFfmpeg();
            if (string.IsNullOrEmpty(_ffmpegPath))
            {
                OfferAutoInstallFfmpeg(true);
                return;
            }
            if (string.IsNullOrEmpty(_ytDlpPath)) DetectYtDlp();

            string referer = _cinRefBox.Text.Trim();
            bool isShow = (_cinKindBox.SelectedIndex == 0);
            string title = string.IsNullOrWhiteSpace(_cinTitleBox.Text) ? (isShow ? "My Show" : "My Movie") : _cinTitleBox.Text.Trim();
            int season = (int)_cinSeasonNum.Value;
            int ep = (int)_cinEpNum.Value;
            string epTitle = string.IsNullOrWhiteSpace(_cinEpTitleBox.Text) ? _cinEpTitleFetched : _cinEpTitleBox.Text.Trim();
            string epOv = _cinEpOverviewFetched;
            string slug = Slugify(title);
            string sub = isShow ? "shows" : "movies";
            string fileStem = isShow ? string.Format("S{0:D2}E{1:D2}", season, ep) : "movie";

            string pUrl = _cinPosterUrl, bUrl = _cinBackdropUrl;
            string mYear = _cinYear, mRating = _cinRating, mGenres = _cinGenres, mCast = _cinCast, mOv = _cinOverview, mImdb = _cinImdbId;

            _cinGrabBtn.Enabled = false;
            _cinGrabBtn.Text = "GRABBING...";
            _cinStatusLbl.Text = "Downloading...";

            Task.Run(() =>
            {
                string tmpDir = Path.Combine(Path.GetTempPath(), "arcadia-cinema-dl");
                Directory.CreateDirectory(tmpDir);
                string rawFile = isLocalFile ? url : Path.Combine(tmpDir, "raw_" + DateTime.UtcNow.Ticks + ".mp4");
                try
                {
                    // 1. Download via yt-dlp/ffmpeg (skipped automatically when importing a local video file)
                    bool downloaded = isLocalFile;
                    if (!isLocalFile && !string.IsNullOrEmpty(_ytDlpPath))
                    {
                        string refArg = string.IsNullOrEmpty(referer) ? "" : " --referer \"" + referer + "\"";
                        string yArgs = "--no-warnings --no-playlist -f \"bestvideo[height<=720][ext=mp4]+bestaudio[ext=m4a]/best[height<=720]/best\" --merge-output-format mp4" +
                                       refArg + " -o \"" + rawFile + "\" \"" + url + "\"";
                        var psi = new ProcessStartInfo(_ytDlpPath, yArgs) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardError = true, RedirectStandardOutput = true };
                        using (var pr = Process.Start(psi))
                        {
                            pr.StandardOutput.ReadToEnd();
                            pr.StandardError.ReadToEnd();
                            pr.WaitForExit();
                            downloaded = (pr.ExitCode == 0 && File.Exists(rawFile) && new FileInfo(rawFile).Length > 10000);
                        }
                    }
                    if (!downloaded)
                    {
                        string hdr = string.IsNullOrEmpty(referer) ? "" : "-headers \"Referer: " + referer + "\r\nUser-Agent: Mozilla/5.0\r\n\" ";
                        string fArgs = "-y " + hdr + "-i \"" + url + "\" -c copy \"" + rawFile + "\"";
                        var psi = new ProcessStartInfo(_ffmpegPath, fArgs) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardError = true };
                        using (var pr = Process.Start(psi))
                        {
                            pr.StandardError.ReadToEnd();
                            pr.WaitForExit();
                            downloaded = (pr.ExitCode == 0 && File.Exists(rawFile) && new FileInfo(rawFile).Length > 10000);
                        }
                    }
                    if (!downloaded) throw new Exception("Could not download video from this link (try adding a Referer header if protected).");

                    Invoke((Action)(() => { _cinStatusLbl.Text = "Compressing to 480x360 MPEG-4 @ 24fps + MP3 22kHz..."; }));

                    // Determine destination: directly to SD\nzeus\games\cinema\ if plugged in, ELSE PC temp queue\cinema-queue\
                    bool directSd = !string.IsNullOrEmpty(_detectedSdRoot);
                    string targetRoot = directSd ? Path.Combine(_detectedSdRoot, "cinema") : GetCinemaQueueRoot();
                    string destDir = Path.Combine(targetRoot, sub, slug);
                    Directory.CreateDirectory(destDir);

                    string finalMp4 = Path.Combine(destDir, fileStem + ".mp4");
                    string cArgs = "-y -i \"" + rawFile + "\" -vf \"scale=480:360:force_original_aspect_ratio=decrease,pad=480:360:(ow-iw)/2:(oh-ih)/2,fps=24\" " +
                                   "-c:v mpeg4 -q:v 6 -maxrate 550k -bufsize 1100k -bf 0 -g 48 -pix_fmt yuv420p " +
                                   "-c:a libmp3lame -b:a 64k -ar 22050 -ac 2 -movflags +faststart \"" + finalMp4 + "\"";
                    var cpsi = new ProcessStartInfo(_ffmpegPath, cArgs) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardError = true };
                    using (var pr = Process.Start(cpsi))
                    {
                        pr.StandardError.ReadToEnd();
                        pr.WaitForExit();
                        if (pr.ExitCode != 0 || !File.Exists(finalMp4)) throw new Exception("FFmpeg compression failed (code " + pr.ExitCode + ").");
                    }

                    // Save poster, backdrop, meta.ini & episode .ini
                    if (!File.Exists(Path.Combine(destDir, "poster.jpg")) && !string.IsNullOrEmpty(pUrl))
                        SaveResizedJpeg(pUrl, Path.Combine(destDir, "poster.jpg"), 180, 270);
                    if (!File.Exists(Path.Combine(destDir, "backdrop.jpg")) && !string.IsNullOrEmpty(bUrl))
                        SaveResizedJpeg(bUrl, Path.Combine(destDir, "backdrop.jpg"), 640, 360);

                    string metaIni =
                        "type=" + (isShow ? "show" : "movie") + "\n" +
                        "title=" + SanitizeIniVal(title) + "\n" +
                        "year=" + SanitizeIniVal(mYear) + "\n" +
                        "rating=" + SanitizeIniVal(mRating) + "\n" +
                        "genres=" + SanitizeIniVal(mGenres) + "\n" +
                        "cast=" + SanitizeIniVal(mCast) + "\n" +
                        "overview=" + SanitizeIniVal(mOv) + "\n" +
                        "imdb=" + SanitizeIniVal(mImdb) + "\n";
                    File.WriteAllText(Path.Combine(destDir, "meta.ini"), metaIni, new System.Text.UTF8Encoding(false));

                    if (isShow)
                    {
                        string epIni =
                            "season=" + season + "\n" +
                            "episode=" + ep + "\n" +
                            "title=" + SanitizeIniVal(string.IsNullOrEmpty(epTitle) ? ("Episode " + ep) : epTitle) + "\n" +
                            "overview=" + SanitizeIniVal(epOv) + "\n" +
                            "duration=S" + season + "E" + ep + "\n";
                        File.WriteAllText(Path.Combine(destDir, fileStem + ".ini"), epIni, new System.Text.UTF8Encoding(false));
                    }

                    long mb = Math.Max(1, new FileInfo(finalMp4).Length / 1048576);
                    string where = directSd ? ("SD:\\nzeus\\games\\cinema\\" + sub + "\\" + slug + "\\") : ("PC Queue (cinema-queue\\" + sub + "\\" + slug + "\\) — click SYNC when SD/USB is plugged in!");

                    Invoke((Action)(() =>
                    {
                        _cinGrabBtn.Enabled = true;
                        _cinGrabBtn.Text = "GRAB & COMPRESS (R36S)";
                        _cinStatusLbl.Text = "Done! " + fileStem + ".mp4 (" + mb + " MB)\r\nSaved to: " + where;
                        Log("[Cinema] Ready: " + title + " " + fileStem + " (" + mb + " MB) -> " + where);
                        if (isShow) _cinEpNum.Value = Math.Min(999, ep + 1);
                        RefreshCinemaQueue();
                    }));
                }
                catch (Exception ex)
                {
                    Invoke((Action)(() =>
                    {
                        _cinGrabBtn.Enabled = true;
                        _cinGrabBtn.Text = "GRAB & COMPRESS (R36S)";
                        _cinStatusLbl.Text = "Error: " + ex.Message;
                        Log("[Cinema] Error: " + ex.Message);
                    }));
                }
                finally
                {
                    try { if (!isLocalFile && File.Exists(rawFile)) File.Delete(rawFile); } catch { }
                }
            });
        }

        private void RefreshCinemaQueue()
        {
            if (_cinQueueList == null) return;
            _cinQueueList.Items.Clear();
            _cinQueueDirs.Clear();
            if (_cinTargetLbl != null)
            {
                _cinTargetLbl.Text = !string.IsNullOrEmpty(_detectedSdRoot)
                    ? "Target: SD Card (" + _detectedSdRoot + "\\cinema\\) — SYNC moves queued files & deletes PC copies"
                    : (_detectedMtp ? "Target: USB MTP (Games\\cinema\\) — SYNC moves queued files & deletes PC copies"
                                    : "No SD/USB detected — downloads stay in cinema-queue\\ until you click SYNC.");
            }
            string qRoot = GetCinemaQueueRoot();
            if (!Directory.Exists(qRoot)) return;
            foreach (string sub in new[] { "shows", "movies" })
            {
                string sd = Path.Combine(qRoot, sub);
                if (!Directory.Exists(sd)) continue;
                foreach (string dir in Directory.GetDirectories(sd))
                {
                    long bytes = 0; int mp4s = 0;
                    foreach (string f in Directory.GetFiles(dir))
                    {
                        bytes += new FileInfo(f).Length;
                        if (f.EndsWith(".mp4", StringComparison.OrdinalIgnoreCase)) mp4s++;
                    }
                    if (mp4s == 0 && bytes == 0) continue;
                    string tag = sub == "shows" ? "[SHOW]" : "[MOVIE]";
                    _cinQueueDirs.Add(dir);
                    _cinQueueList.Items.Add(tag + " " + Path.GetFileName(dir) + "  (" + mp4s + " video, " + Math.Max(1, bytes / 1048576) + " MB)");
                }
            }
        }

        private void DeleteSelectedCinemaQueue()
        {
            int idx = _cinQueueList.SelectedIndex;
            if (idx < 0 || idx >= _cinQueueDirs.Count) return;
            try
            {
                Directory.Delete(_cinQueueDirs[idx], true);
                Log("[Cinema] Deleted queued item " + Path.GetFileName(_cinQueueDirs[idx]));
                RefreshCinemaQueue();
            }
            catch (Exception ex) { _cinStatusLbl.Text = "Delete failed: " + ex.Message; }
        }

        private void SyncCinemaQueueAsync()
        {
            string qRoot = GetCinemaQueueRoot();
            if (!Directory.Exists(qRoot)) { _cinStatusLbl.Text = "Queue is empty."; return; }
            if (string.IsNullOrEmpty(_detectedSdRoot) && !_detectedMtp)
            {
                MessageBox.Show("Plug in your R36S SD card (mount via ACTIONS > Open Card) or connect USB MTP first.\r\n\r\nYour downloads are safely waiting in:\r\n" + qRoot, "No Device Connected", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            _cinSyncBtn.Enabled = false;
            _cinSyncBtn.Text = "SYNCING...";
            _cinStatusLbl.Text = "Syncing queued Cinema shows/movies & freeing PC disk space...";

            Task.Run(() =>
            {
                int moved = 0;
                try
                {
                    foreach (string sub in new[] { "shows", "movies" })
                    {
                        string srcSub = Path.Combine(qRoot, sub);
                        if (!Directory.Exists(srcSub)) continue;
                        foreach (string srcDir in Directory.GetDirectories(srcSub))
                        {
                            string slug = Path.GetFileName(srcDir);
                            string[] files = Directory.GetFiles(srcDir);
                            if (files.Length == 0) { Directory.Delete(srcDir, true); continue; }
                            foreach (string f in files)
                            {
                                string fn = Path.GetFileName(f);
                                long srcLen = new FileInfo(f).Length;
                                if (!string.IsNullOrEmpty(_detectedSdRoot))
                                {
                                    string dstDir = Path.Combine(_detectedSdRoot, "cinema", sub, slug);
                                    Directory.CreateDirectory(dstDir);
                                    string dst = Path.Combine(dstDir, fn);
                                    File.Copy(f, dst, true);
                                    if (!File.Exists(dst) || new FileInfo(dst).Length != srcLen)
                                        throw new Exception("Verify failed after copying " + fn);
                                }
                                else
                                {
                                    CopyFileToMtpStorage(f, "Games", "cinema\\" + sub + "\\" + slug);
                                }
                                // Verified on device -> delete from PC queue immediately!
                                File.Delete(f);
                                moved++;
                            }
                            if (Directory.GetFileSystemEntries(srcDir).Length == 0) Directory.Delete(srcDir, true);
                        }
                    }
                    Invoke((Action)(() =>
                    {
                        _cinSyncBtn.Enabled = true;
                        _cinSyncBtn.Text = "SYNC QUEUE -> SD / CONSOLE";
                        _cinStatusLbl.Text = "Synced " + moved + " file(s) to " + (!string.IsNullOrEmpty(_detectedSdRoot) ? "SD:\\nzeus\\games\\cinema\\" : "USB MTP Games\\cinema\\") + "\r\nRemoved media copies from PC queue!";
                        Log("[Cinema] Synced " + moved + " file(s) and cleaned PC queue.");
                        RefreshCinemaQueue();
                    }));
                }
                catch (Exception ex)
                {
                    Invoke((Action)(() =>
                    {
                        _cinSyncBtn.Enabled = true;
                        _cinSyncBtn.Text = "SYNC QUEUE -> SD / CONSOLE";
                        _cinStatusLbl.Text = "Sync error: " + ex.Message;
                        Log("[Cinema] Sync error: " + ex.Message);
                        RefreshCinemaQueue();
                    }));
                }
            });
        }

        private Panel BuildWebPage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };
            TableLayoutPanel grid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, RowCount = 1 };
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));

            _cardWebCatch = new NeoCard { Dock = DockStyle.Fill, HeaderText = "WEB CATCHER  (SAVE LINKS FOR OFFLINE BROWSER)", Margin = new Padding(2, 0, 6, 4) };
            Label info = new Label
            {
                Text = "Paste any webpage URL (game guide, wiki, Wikipedia, cheat sheet, FAQ) to save it cleanly for the console's offline Browser dock app.",
                Location = new Point(16, 42), Size = new Size(428, 42), Font = new Font("Segoe UI", 8.6f, FontStyle.Regular)
            };
            Label ul = new Label { Text = "Webpage URL:", Location = new Point(16, 92), AutoSize = true, Font = new Font("Segoe UI", 8.6f, FontStyle.Bold) };
            _webUrlBox = new TextBox { Location = new Point(16, 114), Size = new Size(428, 28), Font = new Font("Consolas", 9.5f), BorderStyle = BorderStyle.FixedSingle, Text = "https://" };
            _webFollowChk = new CheckBox
            {
                Text = "Also cache up to 3 internal links (makes clickable [LINK] jumps)",
                Checked = true, Location = new Point(16, 152), Size = new Size(428, 24), Font = new Font("Segoe UI", 8.5f, FontStyle.Bold)
            };
            _webFetchBtn = new NeoButton { Text = "SAVE FOR CONSOLE", Size = new Size(210, 44), Location = new Point(16, 188), ShadowOffset = 3 };
            _webFetchBtn.Click += (s, e) => CatchWebUrlAsync();
            _webImportBtn = new NeoButton { Text = "IMPORT HTML / TXT / MD", Size = new Size(206, 44), Location = new Point(236, 188), ShadowOffset = 3 };
            _webImportBtn.Click += (s, e) => ImportLocalWebFile();

            _webTargetLbl = new Label { Location = new Point(16, 248), Size = new Size(428, 22), Font = new Font("Segoe UI", 8.2f, FontStyle.Bold), Text = "Saves to: SD:\\nzeus\\games\\web\\ or USB Arcadia OS\\Games\\web\\" };
            _webStatusLbl = new Label { Location = new Point(16, 278), Size = new Size(428, 170), Font = new Font("Segoe UI", 8.6f, FontStyle.Regular), Text = "Ready.\r\n\r\nSaves .arcweb v2 articles with inline images & rich formatting.\r\nOn the console: open [Browser] on HOME dock.\r\nUp/Down scroll, L1/R1 page, X Reading Mode (Aa), Y Fullscreen, B Back." };
            _cardWebCatch.Controls.AddRange(new Control[] { info, ul, _webUrlBox, _webFollowChk, _webFetchBtn, _webImportBtn, _webTargetLbl, _webStatusLbl });

            _cardWebSaved = new NeoCard { Dock = DockStyle.Fill, HeaderText = "SAVED PAGES ON SD CARD", Margin = new Padding(6, 0, 2, 4) };
            _webListBox = new ListBox { Location = new Point(16, 42), Size = new Size(428, 344), Font = new Font("Consolas", 8.8f), BorderStyle = BorderStyle.FixedSingle };
            _webRefreshBtn = new NeoButton { Text = "REFRESH LIST", Size = new Size(160, 40), Location = new Point(16, 398), ShadowOffset = 3 };
            _webRefreshBtn.Click += (s, e) => { DetectTargetAsync(); RefreshWebSavedList(); };
            _webDelBtn = new NeoButton { Text = "DELETE SELECTED", Size = new Size(176, 40), Location = new Point(186, 398), ShadowOffset = 3 };
            _webDelBtn.Click += (s, e) => DeleteSelectedWebPage();
            _cardWebSaved.Controls.AddRange(new Control[] { _webListBox, _webRefreshBtn, _webDelBtn });

            grid.Controls.Add(_cardWebCatch, 0, 0);
            grid.Controls.Add(_cardWebSaved, 1, 0);
            p.Controls.Add(grid);
            return p;
        }

        private string Slugify(string s)
        {
            if (string.IsNullOrWhiteSpace(s)) return "page-" + DateTime.Now.ToString("HHmmss");
            string clean = Regex.Replace(s.ToLowerInvariant(), @"[^a-z0-9]+", "-").Trim('-');
            if (clean.Length > 42) clean = clean.Substring(0, 42).Trim('-');
            return string.IsNullOrEmpty(clean) ? "page-" + DateTime.Now.ToString("HHmmss") : clean;
        }

        private string CleanArcInlineHtml(string s)
        {
            if (string.IsNullOrEmpty(s)) return "";
            // Preserve popular inline formatting tags supported natively by Arcadia OS v2.1 Reader
            s = Regex.Replace(s, @"<(/?)(b|strong|i|em|u|ins|s|del|strike|code|sup)\b[^>]*>", m => "<" + m.Groups[1].Value + m.Groups[2].Value.ToLowerInvariant() + ">", RegexOptions.IgnoreCase);
            s = Regex.Replace(s, @"<a\b[^>]*>", "<a>", RegexOptions.IgnoreCase);
            s = Regex.Replace(s, @"<(?!/?(b|strong|i|em|u|ins|s|del|strike|code|sup|a)>)[^>]+>", " ", RegexOptions.IgnoreCase);
            s = WebUtility.HtmlDecode(s);
            s = s.Replace('\u2013', '-').Replace('\u2014', '-').Replace('\u2018', '\'').Replace('\u2019', '\'')
                 .Replace('\u201c', '"').Replace('\u201d', '"').Replace('\u00a0', ' ').Replace("\u2026", "...")
                 .Replace('\u00e9', 'e').Replace('\u00c9', 'E').Replace('\u00e8', 'e').Replace("\u200b", "");
            return Regex.Replace(s, @"\s+", " ").Trim();
        }

        private byte[] ResizeToJpegBytes(byte[] raw, int maxW, int maxH)
        {
            try
            {
                using (var ms = new MemoryStream(raw))
                using (var src = Image.FromStream(ms))
                {
                    if (src.Width < 120 || src.Height < 64) return null;
                    double scale = Math.Min(1.0, Math.Min((double)maxW / src.Width, (double)maxH / src.Height));
                    int dw = Math.Max(32, (int)Math.Round(src.Width * scale));
                    int dh = Math.Max(24, (int)Math.Round(src.Height * scale));
                    using (var bmp = new Bitmap(dw, dh, PixelFormat.Format24bppRgb))
                    using (var g = Graphics.FromImage(bmp))
                    {
                        g.Clear(Color.White);
                        g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                        g.DrawImage(src, 0, 0, dw, dh);
                        using (var oms = new MemoryStream())
                        {
                            ImageCodecInfo jpg = null;
                            foreach (var c in ImageCodecInfo.GetImageEncoders())
                                if (c.MimeType == "image/jpeg") { jpg = c; break; }
                            if (jpg != null)
                            {
                                var ep = new EncoderParameters(1);
                                ep.Param[0] = new EncoderParameter(System.Drawing.Imaging.Encoder.Quality, 86L);
                                bmp.Save(oms, jpg, ep);
                            }
                            else bmp.Save(oms, ImageFormat.Jpeg);
                            return oms.ToArray();
                        }
                    }
                }
            }
            catch { return null; }
        }

        private void SaveArcWebAssetToDevice(string assetFolder, string fileName, byte[] data)
        {
            if (data == null || data.Length == 0) return;
            if (!string.IsNullOrEmpty(_detectedSdRoot))
            {
                string dir = Path.Combine(_detectedSdRoot, "web", assetFolder);
                Directory.CreateDirectory(dir);
                File.WriteAllBytes(Path.Combine(dir, fileName), data);
            }
            else if (_detectedMtp)
            {
                string tmp = Path.Combine(Path.GetTempPath(), "arcadia-web", assetFolder);
                Directory.CreateDirectory(tmp);
                string lp = Path.Combine(tmp, fileName);
                File.WriteAllBytes(lp, data);
                try { CopyFileToMtpStorage(lp, "Games", Path.Combine("web", assetFolder)); } catch { }
            }
            else
            {
                string dir = Path.Combine(_exeDir, "saved-web", assetFolder);
                Directory.CreateDirectory(dir);
                File.WriteAllBytes(Path.Combine(dir, fileName), data);
            }
        }

        private string HtmlToArcWeb(string url, string html, out string outTitle, out List<KeyValuePair<string, string>> internalLinks)
        {
            return HtmlToArcWebV2(url, html, null, null, out outTitle, out internalLinks);
        }

        private string HtmlToArcWebV2(string url, string html, WebClient wc, string slugHint, out string outTitle, out List<KeyValuePair<string, string>> internalLinks)
        {
            internalLinks = new List<KeyValuePair<string, string>>();
            Match tm = Regex.Match(html, @"<title[^>]*>(.*?)</title>", RegexOptions.IgnoreCase | RegexOptions.Singleline);
            outTitle = tm.Success ? Regex.Replace(WebUtility.HtmlDecode(tm.Groups[1].Value), @"\s+", " ").Trim() : url;
            outTitle = Regex.Replace(outTitle, @"\s*[-|]\s*Wikipedia.*$", "", RegexOptions.IgnoreCase).Trim();
            if (outTitle.Length > 84) outTitle = outTitle.Substring(0, 84);
            string slug = string.IsNullOrEmpty(slugHint) ? Slugify(outTitle) : slugHint;

            Uri baseUri = null;
            try { baseUri = new Uri(url); } catch { }

            // Drop clutter blocks (scripts, nav, footers, forms, edit links)
            string body = Regex.Replace(html, @"<(script|style|noscript|svg|nav|footer|header|iframe|form)[^>]*>.*?</\1>", " ", RegexOptions.IgnoreCase | RegexOptions.Singleline);
            body = Regex.Replace(body, @"<!--.*?-->", " ", RegexOptions.Singleline);
            body = Regex.Replace(body, @"<span[^>]*class=[""'][^""']*mw-editsection[^""']*[""'][^>]*>.*?</span>", " ", RegexOptions.IgnoreCase | RegexOptions.Singleline);

            // Capture up to 3 same-host readable links before stripping tags
            if (baseUri != null)
            {
                HashSet<string> seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                foreach (Match am in Regex.Matches(body, @"<a\s+[^>]*href\s*=\s*[""']([^""'#]+)[""'][^>]*>(.*?)</a>", RegexOptions.IgnoreCase | RegexOptions.Singleline))
                {
                    if (internalLinks.Count >= 3) break;
                    string href = WebUtility.HtmlDecode(am.Groups[1].Value).Trim();
                    string label = Regex.Replace(Regex.Replace(am.Groups[2].Value, @"<[^>]+>", " "), @"\s+", " ").Trim();
                    label = WebUtility.HtmlDecode(label);
                    if (label.Length < 4 || label.Length > 60) continue;
                    Uri resolved;
                    if (!Uri.TryCreate(baseUri, href, out resolved)) continue;
                    if (!resolved.Host.Equals(baseUri.Host, StringComparison.OrdinalIgnoreCase)) continue;
                    if (resolved.AbsoluteUri.Equals(baseUri.AbsoluteUri, StringComparison.OrdinalIgnoreCase)) continue;
                    if (Regex.IsMatch(resolved.AbsolutePath, @"\.(png|jpg|jpeg|gif|svg|css|js|pdf|zip|ico)$", RegexOptions.IgnoreCase)) continue;
                    if (seen.Add(resolved.AbsoluteUri))
                        internalLinks.Add(new KeyValuePair<string, string>(resolved.AbsoluteUri, label));
                }
            }

            // Optionally fetch up to 5 real article images for inline @IMG| rendering!
            int imgSaved = 0;
            string assetDir = slug + "_assets";
            if (wc != null && baseUri != null)
            {
                HashSet<string> seenImgs = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                body = Regex.Replace(body, @"<img\b([^>]*)>", m =>
                {
                    if (imgSaved >= 5) return " ";
                    string attrs = m.Groups[1].Value;
                    Match sm = Regex.Match(attrs, @"(?:data-src|src)\s*=\s*[""']([^""']+)[""']", RegexOptions.IgnoreCase);
                    if (!sm.Success) return " ";
                    string rawSrc = WebUtility.HtmlDecode(sm.Groups[1].Value).Trim();
                    if (rawSrc.StartsWith("//")) rawSrc = baseUri.Scheme + ":" + rawSrc;
                    if (rawSrc.StartsWith("data:", StringComparison.OrdinalIgnoreCase)) return " ";
                    if (Regex.IsMatch(rawSrc, @"(logo-wiki|commons-logo|ambox|padlock|edit-|icon|sprite|badge|1x1|pixel|avatar)", RegexOptions.IgnoreCase)) return " ";
                    Uri iu;
                    if (!Uri.TryCreate(baseUri, rawSrc, out iu)) return " ";
                    if (!seenImgs.Add(iu.AbsoluteUri)) return " ";
                    try
                    {
                        byte[] raw = wc.DownloadData(iu.AbsoluteUri);
                        byte[] jpg = ResizeToJpegBytes(raw, 520, 270);
                        if (jpg == null) return " ";
                        imgSaved++;
                        string fn = "img_" + imgSaved + ".jpg";
                        SaveArcWebAssetToDevice(assetDir, fn, jpg);
                        Match am = Regex.Match(attrs, @"alt\s*=\s*[""']([^""']*)[""']", RegexOptions.IgnoreCase);
                        string cap = am.Success ? CleanArcInlineHtml(am.Groups[1].Value) : "";
                        if (cap.Length > 92) cap = cap.Substring(0, 92);
                        return "\n@IMG|" + assetDir + "/" + fn + "|" + cap + "\n";
                    }
                    catch { return " "; }
                }, RegexOptions.IgnoreCase | RegexOptions.Singleline);
            }

            // Convert semantic blocks to .arcweb v2 markup (preserving inline formatting!)
            body = Regex.Replace(body, @"<h1[^>]*>(.*?)</h1>", m => "\n# " + StripTags(m.Groups[1].Value) + "\n\n", RegexOptions.IgnoreCase | RegexOptions.Singleline);
            body = Regex.Replace(body, @"<h2[^>]*>(.*?)</h2>", m => "\n---\n## " + StripTags(m.Groups[1].Value) + "\n", RegexOptions.IgnoreCase | RegexOptions.Singleline);
            body = Regex.Replace(body, @"<h[3456][^>]*>(.*?)</h[3456]>", m => "\n### " + StripTags(m.Groups[1].Value) + "\n", RegexOptions.IgnoreCase | RegexOptions.Singleline);
            body = Regex.Replace(body, @"<li[^>]*>(.*?)</li>", m => "\n* " + CleanArcInlineHtml(m.Groups[1].Value), RegexOptions.IgnoreCase | RegexOptions.Singleline);
            body = Regex.Replace(body, @"<blockquote[^>]*>(.*?)</blockquote>", m => "\n> " + CleanArcInlineHtml(m.Groups[1].Value) + "\n", RegexOptions.IgnoreCase | RegexOptions.Singleline);
            body = Regex.Replace(body, @"<pre[^>]*>(.*?)</pre>", m => "\n```\n" + StripTags(m.Groups[1].Value) + "\n```\n", RegexOptions.IgnoreCase | RegexOptions.Singleline);
            body = Regex.Replace(body, @"<hr\b[^>]*>", "\n---\n", RegexOptions.IgnoreCase);
            body = Regex.Replace(body, @"<(p|div|br|tr)[^>]*>", "\n", RegexOptions.IgnoreCase);

            var bodyLines = new List<string>();
            int wordCount = 0;
            bool inCode = false;
            int blanks = 0;
            foreach (string rawLn in body.Split(new[] { '\r', '\n' }))
            {
                string t = rawLn.Trim();
                if (t == "```") { inCode = !inCode; bodyLines.Add(t); continue; }
                if (inCode) { bodyLines.Add(t); continue; }
                if (t.StartsWith("@IMG|", StringComparison.Ordinal)) { blanks = 0; bodyLines.Add(t); continue; }
                if (t == "---" || t.StartsWith("# ") || t.StartsWith("## ") || t.StartsWith("### ") || t.StartsWith("* ") || t.StartsWith("> "))
                {
                    blanks = 0;
                    bodyLines.Add(t);
                    wordCount += t.Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries).Length;
                    continue;
                }
                string ln = CleanArcInlineHtml(t);
                if (string.IsNullOrEmpty(ln))
                {
                    if (blanks == 0) bodyLines.Add("");
                    blanks++;
                }
                else
                {
                    blanks = 0;
                    wordCount += ln.Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries).Length;
                    // Wrap very long paragraphs so the console's 1024-byte fgets buffer never splits mid-word
                    while (ln.Length > 680)
                    {
                        int sp = ln.LastIndexOf(' ', 680);
                        if (sp < 200) sp = 680;
                        bodyLines.Add(ln.Substring(0, sp).Trim());
                        ln = ln.Substring(sp).Trim();
                    }
                    if (ln.Length > 0) bodyLines.Add(ln);
                }
            }
            int mins = Math.Max(1, (wordCount + 199) / 200);
            string site = baseUri != null ? baseUri.Host : "Local File";

            var sb = new System.Text.StringBuilder();
            sb.AppendLine("TITLE: " + outTitle);
            sb.AppendLine("SITE: " + site);
            sb.AppendLine("URL: " + url);
            sb.AppendLine("SAVED: " + DateTime.Now.ToString("yyyy-MM-dd"));
            sb.AppendLine("READTIME: " + mins + " min read");
            sb.AppendLine("---");
            foreach (string ln in bodyLines) sb.AppendLine(ln);
            return sb.ToString();
        }

        private string StripTags(string s)
        {
            string t = Regex.Replace(s, @"<[^>]+>", " ");
            return WebUtility.HtmlDecode(t);
        }

        private void SaveArcWebToDevice(string fname, string content)
        {
            if (!string.IsNullOrEmpty(_detectedSdRoot))
            {
                string webDir = Path.Combine(_detectedSdRoot, "web");
                Directory.CreateDirectory(webDir);
                File.WriteAllText(Path.Combine(webDir, fname), content, System.Text.Encoding.UTF8);
            }
            else if (_detectedMtp)
            {
                string tmp = Path.Combine(Path.GetTempPath(), "arcadia-web");
                Directory.CreateDirectory(tmp);
                string lp = Path.Combine(tmp, fname);
                File.WriteAllText(lp, content, System.Text.Encoding.UTF8);
                CopyFileToMtpStorage(lp, "Games", "web");
            }
            else
            {
                string localDir = Path.Combine(_exeDir, "saved-web");
                Directory.CreateDirectory(localDir);
                File.WriteAllText(Path.Combine(localDir, fname), content, System.Text.Encoding.UTF8);
            }
        }

        private void CatchWebUrlAsync()
        {
            string url = _webUrlBox.Text.Trim();
            if (!url.StartsWith("http://", StringComparison.OrdinalIgnoreCase) && !url.StartsWith("https://", StringComparison.OrdinalIgnoreCase))
            {
                MessageBox.Show("Enter a valid http:// or https:// URL.", "Invalid URL", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            bool follow = _webFollowChk.Checked;
            _webFetchBtn.Enabled = false;
            _webFetchBtn.Text = "CATCHING...";
            _webStatusLbl.Text = "Fetching " + url + "...";

            Task.Run(() =>
            {
                try
                {
                    using (WebClient wc = new WebClient())
                    {
                        wc.Encoding = System.Text.Encoding.UTF8;
                        wc.Headers.Add("User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64) ArcadiaWebCatcher/1.0");
                        string html = wc.DownloadString(url);
                        string title;
                        List<KeyValuePair<string, string>> links;
                        string arc = HtmlToArcWebV2(url, html, wc, null, out title, out links);
                        string mainFile = Slugify(title) + ".arcweb";

                        int extraSaved = 0;
                        if (follow && links.Count > 0)
                        {
                            var linkBlock = new System.Text.StringBuilder();
                            linkBlock.AppendLine();
                            linkBlock.AppendLine("## Linked Cached Pages");
                            foreach (var lk in links)
                            {
                                try
                                {
                                    string lhtml = wc.DownloadString(lk.Key);
                                    string lt;
                                    List<KeyValuePair<string, string>> unused;
                                    string larc = HtmlToArcWeb(lk.Key, lhtml, out lt, out unused);
                                    string lf = Slugify(lt) + ".arcweb";
                                    SaveArcWebToDevice(lf, larc);
                                    linkBlock.AppendLine("@LINK|" + lf + "|" + lk.Value);
                                    extraSaved++;
                                }
                                catch { }
                            }
                            if (extraSaved > 0) arc += linkBlock.ToString();
                        }

                        SaveArcWebToDevice(mainFile, arc);
                        string where = !string.IsNullOrEmpty(_detectedSdRoot) ? "SD:\\nzeus\\games\\web\\" : (_detectedMtp ? "Arcadia OS\\Games\\web\\" : "saved-web\\ (no device plugged in)");
                        Invoke((Action)(() =>
                        {
                            _webFetchBtn.Enabled = true;
                            _webFetchBtn.Text = "SAVE FOR CONSOLE";
                            _webStatusLbl.Text = "Saved: " + title + "\r\nFile: " + where + mainFile +
                                                 (extraSaved > 0 ? "\r\nCached " + extraSaved + " linked page(s) too!" : "");
                            Log("[Web] Saved " + mainFile + " to " + where);
                            RefreshWebSavedList();
                        }));
                    }
                }
                catch (Exception ex)
                {
                    Invoke((Action)(() =>
                    {
                        _webFetchBtn.Enabled = true;
                        _webFetchBtn.Text = "SAVE FOR CONSOLE";
                        _webStatusLbl.Text = "Failed: " + ex.Message;
                        Log("[Web] Error: " + ex.Message);
                    }));
                }
            });
        }

        private void ImportLocalWebFile()
        {
            using (OpenFileDialog ofd = new OpenFileDialog { Filter = "Web / Text|*.html;*.htm;*.txt;*.md|All Files|*.*" })
            {
                if (ofd.ShowDialog() != DialogResult.OK) return;
                try
                {
                    string raw = File.ReadAllText(ofd.FileName, System.Text.Encoding.UTF8);
                    string ext = Path.GetExtension(ofd.FileName).ToLowerInvariant();
                    string fname, outTxt;
                    if (ext == ".html" || ext == ".htm")
                    {
                        string t; List<KeyValuePair<string, string>> unused;
                        outTxt = HtmlToArcWeb("file://" + Path.GetFileName(ofd.FileName), raw, out t, out unused);
                        fname = Slugify(t) + ".arcweb";
                    }
                    else
                    {
                        outTxt = raw;
                        fname = Slugify(Path.GetFileNameWithoutExtension(ofd.FileName)) + ext;
                    }
                    SaveArcWebToDevice(fname, outTxt);
                    _webStatusLbl.Text = "Imported: " + fname;
                    Log("[Web] Imported " + fname);
                    RefreshWebSavedList();
                }
                catch (Exception ex) { _webStatusLbl.Text = "Import failed: " + ex.Message; }
            }
        }

        private void RefreshWebSavedList()
        {
            if (_webListBox == null) return;
            _webListBox.Items.Clear();
            _webSavedPaths.Clear();
            string dir = !string.IsNullOrEmpty(_detectedSdRoot) ? Path.Combine(_detectedSdRoot, "web") : Path.Combine(_exeDir, "saved-web");
            if (_webTargetLbl != null)
                _webTargetLbl.Text = !string.IsNullOrEmpty(_detectedSdRoot) ? "Target: " + dir : (_detectedMtp ? "Target: Arcadia OS\\Games\\web\\ (USB MTP)" : "Target: saved-web\\ (plug SD or USB)");
            if (!Directory.Exists(dir)) return;
            foreach (string f in Directory.GetFiles(dir))
            {
                string ext = Path.GetExtension(f).ToLowerInvariant();
                if (ext != ".arcweb" && ext != ".txt" && ext != ".md") continue;
                string fn = Path.GetFileName(f);
                if (fn.Equals("index.txt", StringComparison.OrdinalIgnoreCase)) continue;
                _webSavedPaths.Add(f);
                _webListBox.Items.Add(fn + "  (" + (new FileInfo(f).Length / 1024 + 1) + " KB)");
            }
        }

        private void DeleteSelectedWebPage()
        {
            int idx = _webListBox.SelectedIndex;
            if (idx < 0 || idx >= _webSavedPaths.Count) return;
            try
            {
                File.Delete(_webSavedPaths[idx]);
                Log("[Web] Deleted " + Path.GetFileName(_webSavedPaths[idx]));
                RefreshWebSavedList();
            }
            catch (Exception ex) { _webStatusLbl.Text = "Delete failed: " + ex.Message; }
        }

        private void InitDefaultDeckTiles()
        {
            _deckTiles = new List<DeckTile>
            {
                new DeckTile { Label = "PLAY / PAUSE", Sub = "Media",          Kind = "MEDIA", Value = "0x00CD" },
                new DeckTile { Label = "NEXT TRACK",   Sub = "Media",          Kind = "MEDIA", Value = "0x00B5" },
                new DeckTile { Label = "PREV TRACK",   Sub = "Media",          Kind = "MEDIA", Value = "0x00B6" },
                new DeckTile { Label = "MUTE AUDIO",   Sub = "Media",          Kind = "MEDIA", Value = "0x00E2" },
                new DeckTile { Label = "SCREENSHOT",   Sub = "Win+Shift+S",    Kind = "KEY",   Value = "0x0A 0x16" },
                new DeckTile { Label = "TASK MGR",     Sub = "Ctrl+Shift+Esc", Kind = "KEY",   Value = "0x03 0x29" },
                new DeckTile { Label = "LOCK PC",      Sub = "Win+L",          Kind = "KEY",   Value = "0x08 0x0F" },
                new DeckTile { Label = "DESKTOP",      Sub = "Win+D",          Kind = "KEY",   Value = "0x08 0x07" },
                new DeckTile { Label = "COPY",         Sub = "Ctrl+C",         Kind = "KEY",   Value = "0x01 0x06" },
                new DeckTile { Label = "PASTE",        Sub = "Ctrl+V",         Kind = "KEY",   Value = "0x01 0x19" },
                new DeckTile { Label = "UNDO",         Sub = "Ctrl+Z",         Kind = "KEY",   Value = "0x01 0x1D" },
                new DeckTile { Label = "ALT+TAB",      Sub = "Switch App",     Kind = "KEY",   Value = "0x04 0x2B" },
            };
        }

        private static string DeckControlName(int id)
        {
            switch (id)
            {
                case 0: return "A BUTTON";
                case 1: return "B BUTTON";
                case 2: return "X BUTTON";
                case 3: return "Y BUTTON";
                case 4: return "SELECT";
                case 5: return "START";
                case 6: return "EXTRA 7";
                case 7: return "EXTRA 8";
                case 8: return "D-PAD UP";
                case 9: return "D-PAD DOWN";
                case 10: return "D-PAD LEFT";
                case 11: return "D-PAD RIGHT";
                case 100: return "L-STICK DIAL";
                case 101: return "R-STICK DIAL";
                default: return "TILE " + (id + 1);
            }
        }

        private static int DialCodeToIndex(string code)
        {
            for (int i = 0; i < _deckDialCodes.Length; i++)
                if (string.Equals(_deckDialCodes[i], code, StringComparison.OrdinalIgnoreCase)) return i;
            return 0;
        }

        private static string DialShortTag(string code)
        {
            switch ((code ?? "OFF").ToUpperInvariant())
            {
                case "VOL": return "VOL";
                case "SCROLL": return "SCRL";
                case "MOUSE": return "MOUSE";
                case "BRIGHT": return "BRT";
                default: return "OFF";
            }
        }

        private static string DialDescription(string code)
        {
            switch ((code ?? "OFF").ToUpperInvariant())
            {
                case "VOL": return "Tilt stick up/down or rotate to adjust Windows master volume.";
                case "SCROLL": return "Use the analog stick as a smooth vertical/horizontal scroll wheel.";
                case "MOUSE": return "Move the PC mouse cursor smoothly using this analog stick.";
                case "BRIGHT": return "Adjust display brightness steps up/down when supported on PC.";
                default: return "Stick stays in standard mode with no Deck dial action assigned.";
            }
        }

        private void BuildDeckHitZones()
        {
            _deckHitZones.Clear();
            // Centered vertical R36S silhouette occupies x=116..314 (w=198), y=10..296 (h=286) inside 432x314 canvas
            // D-Pad (left, top): UP=8, DOWN=9, LEFT=10, RIGHT=11
            _deckHitZones.Add(new DeckHitZone { Id = 8, Name = "▲", Rect = new Rectangle(154, 152, 26, 26), IsCircle = false, Accent = Color.FromArgb(255, 138, 128) });
            _deckHitZones.Add(new DeckHitZone { Id = 9, Name = "▼", Rect = new Rectangle(154, 204, 26, 26), IsCircle = false, Accent = Color.FromArgb(255, 138, 128) });
            _deckHitZones.Add(new DeckHitZone { Id = 10, Name = "◄", Rect = new Rectangle(128, 178, 26, 26), IsCircle = false, Accent = Color.FromArgb(255, 138, 128) });
            _deckHitZones.Add(new DeckHitZone { Id = 11, Name = "►", Rect = new Rectangle(180, 178, 26, 26), IsCircle = false, Accent = Color.FromArgb(255, 138, 128) });

            // Face buttons (right, top): Y=3, X=2, A=0, B=1
            _deckHitZones.Add(new DeckHitZone { Id = 3, Name = "Y", Rect = new Rectangle(248, 152, 26, 26), IsCircle = true, Accent = Color.FromArgb(255, 224, 102) });
            _deckHitZones.Add(new DeckHitZone { Id = 2, Name = "X", Rect = new Rectangle(222, 178, 26, 26), IsCircle = true, Accent = Color.FromArgb(116, 192, 252) });
            _deckHitZones.Add(new DeckHitZone { Id = 0, Name = "A", Rect = new Rectangle(274, 178, 26, 26), IsCircle = true, Accent = Color.FromArgb(255, 135, 135) });
            _deckHitZones.Add(new DeckHitZone { Id = 1, Name = "B", Rect = new Rectangle(248, 204, 26, 26), IsCircle = true, Accent = Color.FromArgb(140, 233, 154) });

            // System pills (center): SELECT=4, START=5
            _deckHitZones.Add(new DeckHitZone { Id = 4, Name = "SEL", Rect = new Rectangle(186, 232, 26, 16), IsCircle = false, Accent = Color.FromArgb(208, 191, 255) });
            _deckHitZones.Add(new DeckHitZone { Id = 5, Name = "STA", Rect = new Rectangle(218, 232, 26, 16), IsCircle = false, Accent = Color.FromArgb(255, 224, 102) });

            // Analog Sticks (bottom): L-STICK=100, R-STICK=101
            _deckHitZones.Add(new DeckHitZone { Id = 100, Name = "L", Rect = new Rectangle(146, 248, 36, 36), IsCircle = true, Accent = Color.FromArgb(150, 242, 215) });
            _deckHitZones.Add(new DeckHitZone { Id = 101, Name = "R", Rect = new Rectangle(248, 248, 36, 36), IsCircle = true, Accent = Color.FromArgb(116, 192, 252) });
        }

        private int HitTestDeckConsole(Point pt)
        {
            for (int i = _deckHitZones.Count - 1; i >= 0; i--)
            {
                DeckHitZone z = _deckHitZones[i];
                if (z.IsCircle)
                {
                    float cx = z.Rect.X + z.Rect.Width / 2f;
                    float cy = z.Rect.Y + z.Rect.Height / 2f;
                    float r = z.Rect.Width / 2f + 2f;
                    float dx = pt.X - cx, dy = pt.Y - cy;
                    if (dx * dx + dy * dy <= r * r) return z.Id;
                }
                else if (z.Rect.Contains(pt)) return z.Id;
            }
            return -1;
        }

        private void PaintDeckConsole(object sender, PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.ClearTypeGridFit;
            g.Clear(_th.Card);

            // Subtle blueprint grid in canvas background
            using (Pen gp = new Pen(Color.FromArgb(_th.Dark ? 22 : 16, _th.Border), 1))
            {
                for (int x = 0; x < _deckConsoleCanvas.Width; x += 22) g.DrawLine(gp, x, 0, x, _deckConsoleCanvas.Height);
                for (int y = 0; y < _deckConsoleCanvas.Height; y += 22) g.DrawLine(gp, 0, y, _deckConsoleCanvas.Width, y);
            }

            // Handheld body (no shoulder buttons — only face, D-Pad, Select/Start, and sticks)
            Rectangle body = new Rectangle(116, 8, 198, 282);
            Rectangle shadow = new Rectangle(body.X + 5, body.Y + 5, body.Width, body.Height);
            Color bodyCol = _th.Dark ? Color.FromArgb(46, 50, 62) : Color.FromArgb(38, 42, 52);
            using (GraphicsPath sp = MakeRoundedRect(shadow, 18))
            using (SolidBrush sb = new SolidBrush(Color.FromArgb(_th.Dark ? 120 : 210, _th.Shadow)))
                g.FillPath(sb, sp);
            using (GraphicsPath bp = MakeRoundedRect(body, 18))
            using (SolidBrush bb = new SolidBrush(bodyCol))
            using (Pen bpen = new Pen(_th.Border, 3))
            {
                g.FillPath(bb, bp);
                g.DrawPath(bpen, bp);
            }

            // Mini LCD Screen showing currently selected control + mapping
            Rectangle bezel = new Rectangle(132, 24, 166, 114);
            using (GraphicsPath bzp = MakeRoundedRect(bezel, 8))
            using (SolidBrush bzb = new SolidBrush(Color.FromArgb(15, 17, 22)))
            using (Pen bzpen = new Pen(Color.FromArgb(80, 86, 102), 1.5f))
            {
                g.FillPath(bzb, bzp);
                g.DrawPath(bzpen, bzp);
            }

            Rectangle scr = new Rectangle(140, 32, 150, 98);
            using (SolidBrush sbg = new SolidBrush(Color.FromArgb(20, 26, 36)))
                g.FillRectangle(sbg, scr);

            string selTitle = DeckControlName(_deckSelIdx);
            string selLine1, selTag;
            Color tagCol;
            if (_deckSelIdx == 100)
            {
                selLine1 = _deckDialNames[DialCodeToIndex(_deckLStickDial)];
                selTag = "DIAL";
                tagCol = _th.Mint;
            }
            else if (_deckSelIdx == 101)
            {
                selLine1 = _deckDialNames[DialCodeToIndex(_deckRStickDial)];
                selTag = "DIAL";
                tagCol = _th.Sky;
            }
            else if (_deckSelIdx >= 0 && _deckSelIdx < _deckTiles.Count)
            {
                selLine1 = _deckTiles[_deckSelIdx].Label;
                selTag = _deckTiles[_deckSelIdx].Kind;
                tagCol = selTag == "MACRO" ? _th.Yellow : (selTag == "MEDIA" ? _th.Coral : (selTag == "APP" ? _th.Lime : _th.Sky));
            }
            else { selLine1 = ""; selTag = "KEY"; tagCol = _th.Sky; }

            using (Font fTop = new Font("Segoe UI", 7.2f, FontStyle.Bold))
            using (Font fMain = new Font("Segoe UI", 10.2f, FontStyle.Bold))
            using (Font fSub = new Font("Segoe UI", 7.2f))
            using (SolidBrush wb = new SolidBrush(Color.White))
            using (SolidBrush mb = new SolidBrush(Color.FromArgb(180, 190, 206)))
            using (SolidBrush tb = new SolidBrush(tagCol))
            {
                g.DrawString("SELECTED", fTop, mb, scr.X + 8, scr.Y + 8);
                Rectangle pill = new Rectangle(scr.Right - 50, scr.Y + 7, 42, 15);
                using (SolidBrush pb = new SolidBrush(tagCol)) g.FillRectangle(pb, pill);
                using (SolidBrush pbInk = new SolidBrush(Color.FromArgb(17, 17, 17)))
                {
                    StringFormat sf = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center };
                    g.DrawString(selTag, fTop, pbInk, pill, sf);
                }
                g.DrawString(selTitle, fTop, tb, scr.X + 8, scr.Y + 28);
                RectangleF mainRect = new RectangleF(scr.X + 8, scr.Y + 46, scr.Width - 16, 28);
                StringFormat sfMain = new StringFormat { Trimming = StringTrimming.EllipsisCharacter };
                g.DrawString(selLine1, fMain, wb, mainRect, sfMain);
                string hint = (_deckSelIdx >= 100) ? "Dial mode on right ->" : "Click any button to map";
                g.DrawString(hint, fSub, mb, scr.X + 8, scr.Y + 78);
            }

            // Speaker grille dots in center above Select/Start
            using (SolidBrush db = new SolidBrush(Color.FromArgb(95, 102, 118)))
            {
                for (int r = 0; r < 2; r++)
                    for (int c = 0; c < 4; c++)
                        g.FillEllipse(db, 198 + c * 9, 178 + r * 8, 4, 4);
            }

            // D-pad center hub
            using (SolidBrush hub = new SolidBrush(Color.FromArgb(24, 27, 34)))
                g.FillRectangle(hub, 154, 178, 26, 26);

            // Draw interactive buttons & analog sticks
            StringFormat center = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center };
            foreach (DeckHitZone z in _deckHitZones)
            {
                bool isSel = (z.Id == _deckSelIdx);
                bool isHover = (z.Id == _deckHoverId);
                bool isStick = (z.Id == 100 || z.Id == 101);
                Color fill = isSel ? z.Accent : (isHover ? ControlPaint.Light(z.Accent, 0.25f) : (isStick ? Color.FromArgb(62, 66, 78) : Color.FromArgb(28, 31, 38)));
                Color ink = isSel ? Color.FromArgb(17, 17, 17) : (isHover ? Color.FromArgb(17, 17, 17) : Color.White);

                if (isSel)
                {
                    Rectangle ring = Rectangle.Inflate(z.Rect, 4, 4);
                    using (Pen rp = new Pen(z.Accent, 2.5f))
                    {
                        if (z.IsCircle) g.DrawEllipse(rp, ring);
                        else g.DrawRectangle(rp, ring);
                    }
                }

                using (SolidBrush fb = new SolidBrush(fill))
                using (Pen bp = new Pen(Color.FromArgb(12, 12, 14), 2))
                {
                    if (z.IsCircle)
                    {
                        g.FillEllipse(fb, z.Rect);
                        g.DrawEllipse(bp, z.Rect);
                        if (isStick)
                        {
                            Rectangle inner = Rectangle.Inflate(z.Rect, -7, -7);
                            using (Pen ip = new Pen(isSel ? Color.FromArgb(17, 17, 17) : Color.FromArgb(130, 138, 152), 1.5f))
                                g.DrawEllipse(ip, inner);
                        }
                    }
                    else
                    {
                        using (GraphicsPath zp = MakeRoundedRect(z.Rect, 4))
                        {
                            g.FillPath(fb, zp);
                            g.DrawPath(bp, zp);
                        }
                    }
                }
                using (Font f = new Font("Segoe UI", z.Id == 4 || z.Id == 5 ? 6.0f : (isStick ? 7.8f : 8.2f), FontStyle.Bold))
                using (SolidBrush ib = new SolidBrush(ink))
                    g.DrawString(z.Name, f, ib, z.Rect, center);
            }

            // Callout labels beside the console pointing to the sticks & button groups
            using (Font fCap = new Font("Segoe UI", 7.2f, FontStyle.Bold))
            using (Font fSub = new Font("Segoe UI", 6.8f))
            using (SolidBrush tb = new SolidBrush(_th.Text))
            using (SolidBrush mb = new SolidBrush(_th.Muted))
            using (SolidBrush lCol = new SolidBrush(_th.Dark ? _th.Mint : Color.FromArgb(14, 116, 90)))
            using (SolidBrush rCol = new SolidBrush(_th.Dark ? _th.Sky : Color.FromArgb(24, 100, 171)))
            using (Pen lp = new Pen(_th.Muted, 1f) { DashStyle = DashStyle.Dot })
            {
                g.DrawLine(lp, 84, 191, 126, 191);
                g.DrawString("D-PAD", fCap, tb, 14, 180);
                g.DrawString("4 hotkeys", fSub, mb, 14, 193);

                g.DrawLine(lp, 302, 191, 332, 191);
                g.DrawString("FACE (A/B/X/Y)", fCap, tb, 334, 180);
                g.DrawString("4 hotkeys", fSub, mb, 334, 193);

                g.DrawLine(lp, 94, 266, 144, 266);
                g.DrawString("L-STICK DIAL", fCap, tb, 14, 254);
                g.DrawString(DialShortTag(_deckLStickDial), fCap, lCol, 14, 268);

                g.DrawLine(lp, 286, 266, 332, 266);
                g.DrawString("R-STICK DIAL", fCap, tb, 334, 254);
                g.DrawString(DialShortTag(_deckRStickDial), fCap, rCol, 334, 268);

                g.DrawString("No shoulder buttons (L1/R1/L2/R2 stay free)", fSub, mb, 114, 299);
            }
        }

        private GraphicsPath MakeRoundedRect(Rectangle r, int radius)
        {
            GraphicsPath path = new GraphicsPath();
            int d = radius * 2;
            path.AddArc(r.X, r.Y, d, d, 180, 90);
            path.AddArc(r.Right - d, r.Y, d, d, 270, 90);
            path.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
            path.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
            path.CloseFigure();
            return path;
        }

        private Panel BuildDeckPage()
        {
            InitDefaultDeckTiles();
            BuildDeckHitZones();
            Panel p = new Panel { Dock = DockStyle.Fill };
            TableLayoutPanel grid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, RowCount = 1 };
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));

            _cardDeckGrid = new NeoCard { Dock = DockStyle.Fill, HeaderText = "VISUAL R36S CONSOLE MAP", Margin = new Padding(2, 0, 8, 2) };
            _deckTargetLbl = new Label { Location = new Point(16, 40), Size = new Size(430, 20), Font = new Font("Segoe UI", 8.0f, FontStyle.Bold), Text = "Click any button or analog stick on the R36S to map it." };
            _cardDeckGrid.Controls.Add(_deckTargetLbl);

            _deckConsoleCanvas = new DeckConsoleCanvas { Location = new Point(14, 62), Size = new Size(432, 314) };
            _deckConsoleCanvas.Paint += PaintDeckConsole;
            _deckConsoleCanvas.MouseMove += (s, e) =>
            {
                int hit = HitTestDeckConsole(e.Location);
                if (hit != _deckHoverId) { _deckHoverId = hit; _deckConsoleCanvas.Invalidate(); }
            };
            _deckConsoleCanvas.MouseLeave += (s, e) =>
            {
                if (_deckHoverId != -1) { _deckHoverId = -1; _deckConsoleCanvas.Invalidate(); }
            };
            _deckConsoleCanvas.MouseClick += (s, e) =>
            {
                int hit = HitTestDeckConsole(e.Location);
                if (hit != -1) SelectDeckTile(hit);
            };
            _cardDeckGrid.Controls.Add(_deckConsoleCanvas);

            for (int k = 0; k < 2; k++)
            {
                int slotIdx = 6 + k;
                NeoButton eb = new NeoButton { Location = new Point(16 + k * 218, 382), Size = new Size(212, 34), Font = new Font("Segoe UI", 7.8f, FontStyle.Bold) };
                eb.Click += (s, e) => SelectDeckTile(slotIdx);
                _deckExtraBtns[k] = eb;
                _cardDeckGrid.Controls.Add(eb);
            }

            _deckSaveBtn = new NeoButton { Text = "SAVE & SYNC DECK.INI TO CONSOLE / SD", Location = new Point(16, 424), Size = new Size(288, 40) };
            _deckSaveBtn.Click += (s, e) => SaveDeckIniToDevice();
            _deckResetBtn = new NeoButton { Text = "RESET DEFAULTS", Location = new Point(312, 424), Size = new Size(134, 40) };
            _deckResetBtn.Click += (s, e) =>
            {
                InitDefaultDeckTiles();
                _deckLStickDial = "VOL";
                _deckRStickDial = "MOUSE";
                SelectDeckTile(_deckSelIdx);
                _deckStatusLbl.Text = "Reset buttons & stick dials to defaults (click Save & Sync to apply).";
            };
            _cardDeckGrid.Controls.Add(_deckSaveBtn);
            _cardDeckGrid.Controls.Add(_deckResetBtn);

            _cardDeckEdit = new NeoCard { Dock = DockStyle.Fill, HeaderText = "BUTTON MACRO EDITOR", Margin = new Padding(8, 0, 2, 2) };

            // Panel 1: Standard Button Macro Editor (tiles 0..11)
            _deckMacroPanel = new Panel { Location = new Point(0, 34), Size = new Size(444, 396), BackColor = Color.Transparent };
            Label lLbl = new Label { Text = "BUTTON LABEL", Location = new Point(16, 6), AutoSize = true, Font = new Font("Segoe UI", 8.0f, FontStyle.Bold) };
            _deckLabelBox = new TextBox { Location = new Point(16, 24), Size = new Size(196, 25), MaxLength = 18, Font = new Font("Segoe UI", 9.0f, FontStyle.Bold) };
            Label sLbl = new Label { Text = "SUBTITLE", Location = new Point(226, 6), AutoSize = true, Font = new Font("Segoe UI", 8.0f, FontStyle.Bold) };
            _deckSubBox = new TextBox { Location = new Point(226, 24), Size = new Size(204, 25), MaxLength = 18, Font = new Font("Segoe UI", 9.0f) };

            Label kLbl = new Label { Text = "ACTION TYPE", Location = new Point(16, 56), AutoSize = true, Font = new Font("Segoe UI", 8.0f, FontStyle.Bold) };
            _deckKindBox = new ComboBox { Location = new Point(16, 74), Size = new Size(414, 25), DropDownStyle = ComboBoxStyle.DropDownList, Font = new Font("Segoe UI", 9.0f) };
            _deckKindBox.Items.AddRange(new object[] {
                "MACRO  (Sequence: keys + clicks + mouse + waits + app)",
                "KEY  (Single shortcut: <modHex> <hidHex>)",
                "MEDIA  (Media usage: <usageHex>)",
                "APP  (Launch PC app / .exe file via Manager Deck)"
            });

            Label vLbl = new Label { Text = "COMMAND / MACRO / APP PATH  (separate macro steps with ; )", Location = new Point(16, 106), AutoSize = true, Font = new Font("Segoe UI", 8.0f, FontStyle.Bold) };
            _deckValBox = new TextBox { Location = new Point(16, 124), Size = new Size(414, 62), Multiline = true, ScrollBars = ScrollBars.Vertical, Font = new Font("Consolas", 9.0f) };

            string[] insLabels = { "+ Key", "+ Type", "+ L-Click", "+ R-Click", "+ Move", "+ Scroll", "+ Wait", "+ Media" };
            string[] insSnips = { "KEY 0x01 0x06", "TYPE hello world", "CLICK 1", "CLICK 2", "MOVE 120 0", "SCROLL -3", "WAIT 200", "MEDIA 0x00CD" };
            _deckInsertBtns = new NeoButton[insLabels.Length];
            for (int i = 0; i < insLabels.Length; i++)
            {
                string sn = insSnips[i];
                NeoButton ib = new NeoButton { Text = insLabels[i], Location = new Point(16 + (i % 4) * 105, 194 + (i / 4) * 32), Size = new Size(99, 26), Font = new Font("Segoe UI", 7.8f, FontStyle.Bold) };
                ib.Click += (s, e) => InsertDeckStep(sn);
                _deckInsertBtns[i] = ib;
                _deckMacroPanel.Controls.Add(ib);
            }

            _deckPickAppBtn = new NeoButton { Text = "PICK INSTALLED APP", Location = new Point(16, 262), Size = new Size(160, 30), Font = new Font("Segoe UI", 7.8f, FontStyle.Bold) };
            _deckPickAppBtn.Click += (s, e) => OpenInstalledAppPicker();
            _deckBrowseExeBtn = new NeoButton { Text = "BROWSE .EXE...", Location = new Point(182, 262), Size = new Size(132, 30), Font = new Font("Segoe UI", 7.8f, FontStyle.Bold) };
            _deckBrowseExeBtn.Click += (s, e) => BrowseExeForDeck();
            _deckTestAppBtn = new NeoButton { Text = "TEST RUN", Location = new Point(320, 262), Size = new Size(110, 30), Font = new Font("Segoe UI", 7.8f, FontStyle.Bold) };
            _deckTestAppBtn.Click += (s, e) => TestRunCurrentDeckEditor();

            _deckApplyBtn = new NeoButton { Text = "APPLY TO SELECTED BUTTON", Location = new Point(16, 300), Size = new Size(414, 36) };
            _deckApplyBtn.Click += (s, e) => ApplyDeckEditorToTile();

            _deckHelpLbl = new Label
            {
                Location = new Point(16, 342), Size = new Size(414, 52), Font = new Font("Consolas", 7.6f), UseMnemonic = false,
                Text = "Ops: KEY <mod> <hid> | TYPE <text> | APP <path> | CLICK <1=L,2=R,4=M>\r\n" +
                       "     MOVE <dx> <dy> | SCROLL <dz> | WAIT <ms> | MEDIA <hex>\r\n" +
                       "Mod: 01=Ctrl 02=Shift 04=Alt 08=Win | Key: 04..1D=A..Z 28=Enter 29=Esc"
            };
            _deckMacroPanel.Controls.AddRange(new Control[] { lLbl, _deckLabelBox, sLbl, _deckSubBox, kLbl, _deckKindBox, vLbl, _deckValBox, _deckPickAppBtn, _deckBrowseExeBtn, _deckTestAppBtn, _deckApplyBtn, _deckHelpLbl });

            // Panel 2: Analog Stick Dial Config (L-STICK=100, R-STICK=101)
            _deckDialPanel = new Panel { Location = new Point(0, 34), Size = new Size(444, 396), BackColor = Color.Transparent, Visible = false };
            _deckDialTitleLbl = new Label { Location = new Point(16, 12), Size = new Size(414, 24), Font = new Font("Segoe UI", 10.5f, FontStyle.Bold), Text = "LEFT ANALOG STICK (L-STICK)" };
            Label dModeLbl = new Label { Location = new Point(16, 48), AutoSize = true, Font = new Font("Segoe UI", 8.0f, FontStyle.Bold), Text = "DIAL / CURSOR MODE" };
            _deckDialModeBox = new ComboBox { Location = new Point(16, 68), Size = new Size(414, 28), DropDownStyle = ComboBoxStyle.DropDownList, Font = new Font("Segoe UI", 9.5f, FontStyle.Bold) };
            _deckDialModeBox.Items.AddRange(_deckDialNames);
            _deckDialModeBox.SelectedIndexChanged += (s, e) =>
            {
                if (_deckDialModeBox.SelectedIndex >= 0 && _deckDialDescLbl != null)
                    _deckDialDescLbl.Text = DialDescription(_deckDialCodes[_deckDialModeBox.SelectedIndex]);
            };

            _deckDialDescLbl = new Label { Location = new Point(16, 108), Size = new Size(414, 48), Font = new Font("Segoe UI", 9.0f), Text = DialDescription("VOL") };
            _deckDialApplyBtn = new NeoButton { Text = "APPLY DIAL MODE TO STICK", Location = new Point(16, 168), Size = new Size(414, 40) };
            _deckDialApplyBtn.Click += (s, e) => ApplyDeckDialToStick();

            _deckDialNoteLbl = new Label
            {
                Location = new Point(16, 224), Size = new Size(414, 148), Font = new Font("Segoe UI", 8.5f),
                BorderStyle = BorderStyle.FixedSingle, Padding = new Padding(10), UseMnemonic = false,
                Text = "HARDWARE NOTE (R36S V2.7 CLONE):\r\n\r\n" +
                       "The R36S V2.7 clone PCB wires the analog sticks in parallel with the D-Pad and ABXY digital traces (no separate EV_ABS analog sensor).\r\n\r\n" +
                       "Dial & mouse modes are saved in deck.ini as # DIAL|LSTICK / # DIAL|RSTICK directives and activate when real EV_ABS sticks are present or over live Manager Deck."
            };
            _deckDialPanel.Controls.AddRange(new Control[] { _deckDialTitleLbl, dModeLbl, _deckDialModeBox, _deckDialDescLbl, _deckDialApplyBtn, _deckDialNoteLbl });

            _deckStatusLbl = new Label { Location = new Point(16, 434), Size = new Size(414, 36), Font = new Font("Segoe UI", 8.2f, FontStyle.Bold), UseMnemonic = false, Text = "Tip: Press FN+START inside Controller app to switch Pad <-> Deck." };
            _cardDeckEdit.Controls.AddRange(new Control[] { _deckMacroPanel, _deckDialPanel, _deckStatusLbl });

            grid.Controls.Add(_cardDeckGrid, 0, 0);
            grid.Controls.Add(_cardDeckEdit, 1, 0);
            p.Controls.Add(grid);
            SelectDeckTile(0);
            return p;
        }

        private List<KeyValuePair<string, string>> ScanInstalledPcApps()
        {
            var dict = new SortedDictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            string[] builtIns = {
                "Calculator|calc.exe",
                "Command Prompt|cmd.exe",
                "File Explorer|explorer.exe",
                "Notepad|notepad.exe",
                "Paint|mspaint.exe",
                "PowerShell|powershell.exe",
                "Settings|ms-settings:",
                "Snipping Tool|SnippingTool.exe",
                "Task Manager|taskmgr.exe"
            };
            foreach (string bi in builtIns)
            {
                string[] ps = bi.Split('|');
                if (!dict.ContainsKey(ps[0])) dict[ps[0]] = ps[1];
            }

            string[] roots = {
                Environment.GetFolderPath(Environment.SpecialFolder.CommonPrograms),
                Environment.GetFolderPath(Environment.SpecialFolder.Programs)
            };
            foreach (string root in roots)
            {
                if (string.IsNullOrEmpty(root) || !Directory.Exists(root)) continue;
                try
                {
                    foreach (string lnk in Directory.GetFiles(root, "*.lnk", SearchOption.AllDirectories))
                    {
                        string name = Path.GetFileNameWithoutExtension(lnk).Trim();
                        string low = name.ToLowerInvariant();
                        if (string.IsNullOrEmpty(name)) continue;
                        if (low.Contains("uninstall") || low.Contains("readme") || low.Contains("help") || low.Contains("license") || low.Contains("website")) continue;
                        if (!dict.ContainsKey(name)) dict[name] = lnk;
                    }
                }
                catch { }
            }
            var list = new List<KeyValuePair<string, string>>();
            foreach (var kv in dict) list.Add(kv);
            return list;
        }

        private void ApplyPickedAppToDeckEditor(string appName, string targetPath)
        {
            string lbl = (appName ?? "APP").Trim().ToUpperInvariant();
            if (lbl.Length > 18) lbl = lbl.Substring(0, 18).Trim();
            _deckLabelBox.Text = lbl;
            _deckSubBox.Text = "Launch App";
            _deckKindBox.SelectedIndex = 3; // APP
            _deckValBox.Text = targetPath;
            _deckStatusLbl.Text = "Selected app: " + appName + ". Click [APPLY] then [SAVE & SYNC].";
        }

        private void OpenInstalledAppPicker()
        {
            List<KeyValuePair<string, string>> allApps = ScanInstalledPcApps();
            using (Form dlg = new Form())
            {
                dlg.Text = "Pick Installed PC App (" + allApps.Count + " found)";
                dlg.Size = new Size(480, 520);
                dlg.StartPosition = FormStartPosition.CenterParent;
                dlg.FormBorderStyle = FormBorderStyle.FixedDialog;
                dlg.MaximizeBox = false; dlg.MinimizeBox = false;
                dlg.BackColor = _th.Card; dlg.ForeColor = _th.Text;

                Label hdr = new Label { Text = "SEARCH INSTALLED APPS (Start Menu + Windows tools):", Location = new Point(14, 12), AutoSize = true, Font = new Font("Segoe UI", 8.5f, FontStyle.Bold), ForeColor = _th.Text };
                TextBox search = new TextBox { Location = new Point(14, 34), Size = new Size(436, 26), Font = new Font("Segoe UI", 9.5f), BackColor = _th.LogBg, ForeColor = _th.Text };
                ListBox lb = new ListBox { Location = new Point(14, 68), Size = new Size(436, 356), Font = new Font("Segoe UI", 9.5f), BackColor = _th.LogBg, ForeColor = _th.Text };
                NeoButton btnOk = new NeoButton { Text = "SELECT APP", Location = new Point(14, 432), Size = new Size(214, 38), FillColor = _th.Mint, InkColor = Color.FromArgb(17, 17, 17), BorderColor = _th.Border, ShadowColor = _th.Shadow };
                NeoButton btnBrowse = new NeoButton { Text = "BROWSE .EXE...", Location = new Point(236, 432), Size = new Size(122, 38), FillColor = _th.Yellow, InkColor = Color.FromArgb(17, 17, 17), BorderColor = _th.Border, ShadowColor = _th.Shadow };
                NeoButton btnCancel = new NeoButton { Text = "CANCEL", Location = new Point(364, 432), Size = new Size(86, 38), FillColor = _th.Coral, InkColor = Color.FromArgb(17, 17, 17), BorderColor = _th.Border, ShadowColor = _th.Shadow };

                var shown = new List<KeyValuePair<string, string>>();
                Action fill = () =>
                {
                    string q = search.Text.Trim();
                    lb.BeginUpdate();
                    lb.Items.Clear();
                    shown.Clear();
                    foreach (var kv in allApps)
                    {
                        if (q.Length == 0 || kv.Key.IndexOf(q, StringComparison.OrdinalIgnoreCase) >= 0)
                        {
                            shown.Add(kv);
                            lb.Items.Add(kv.Key);
                        }
                    }
                    lb.EndUpdate();
                    if (lb.Items.Count > 0) lb.SelectedIndex = 0;
                };
                search.TextChanged += (s, e) => fill();
                Action commit = () =>
                {
                    if (lb.SelectedIndex >= 0 && lb.SelectedIndex < shown.Count)
                    {
                        var kv = shown[lb.SelectedIndex];
                        ApplyPickedAppToDeckEditor(kv.Key, kv.Value);
                        dlg.DialogResult = DialogResult.OK;
                        dlg.Close();
                    }
                };
                lb.DoubleClick += (s, e) => commit();
                btnOk.Click += (s, e) => commit();
                btnBrowse.Click += (s, e) => { dlg.Close(); BrowseExeForDeck(); };
                btnCancel.Click += (s, e) => dlg.Close();

                dlg.Controls.AddRange(new Control[] { hdr, search, lb, btnOk, btnBrowse, btnCancel });
                fill();
                dlg.ShowDialog(this);
            }
        }

        private void BrowseExeForDeck()
        {
            using (OpenFileDialog ofd = new OpenFileDialog())
            {
                ofd.Title = "Select Executable or Shortcut to Launch";
                ofd.Filter = "Apps & Shortcuts (*.exe;*.lnk;*.bat;*.cmd)|*.exe;*.lnk;*.bat;*.cmd|All files (*.*)|*.*";
                if (ofd.ShowDialog(this) == DialogResult.OK)
                {
                    string name = Path.GetFileNameWithoutExtension(ofd.FileName);
                    ApplyPickedAppToDeckEditor(name, ofd.FileName);
                }
            }
        }

        private void TestRunCurrentDeckEditor()
        {
            try
            {
                string v = _deckValBox.Text.Trim();
                if (string.IsNullOrEmpty(v)) return;
                if (_deckKindBox.SelectedIndex == 3)
                    Process.Start(new ProcessStartInfo(v.Trim('"')) { UseShellExecute = true });
                else if (_deckKindBox.SelectedIndex == 0)
                    foreach (string st in v.Split(';')) ExecWin32SingleStep(st);
                else if (_deckKindBox.SelectedIndex == 2)
                    ExecWin32SingleStep("MEDIA " + v);
                else
                    ExecWin32SingleStep("KEY " + v);
                _deckStatusLbl.Text = "Test ran current button action on PC.";
            }
            catch (Exception ex) { _deckStatusLbl.Text = "Test run failed: " + ex.Message; }
        }

        private void InsertDeckStep(string snippet)
        {
            _deckKindBox.SelectedIndex = 0; // auto-switch to MACRO
            string cur = _deckValBox.Text.Trim();
            _deckValBox.Text = string.IsNullOrEmpty(cur) ? snippet : cur + " ; " + snippet;
            _deckValBox.SelectionStart = _deckValBox.Text.Length;
            _deckValBox.Focus();
        }

        private void RefreshDeckGridUI()
        {
            if (_deckConsoleCanvas != null)
            {
                _deckConsoleCanvas.BackColor = _th.Card;
                _deckConsoleCanvas.Invalidate();
            }
            if (_deckExtraBtns != null)
            {
                Color[] cols = { _th.Mint, _th.Sky };
                for (int k = 0; k < 2; k++)
                {
                    if (_deckExtraBtns[k] == null) continue;
                    int idx = 6 + k;
                    DeckTile t = _deckTiles[idx];
                    bool sel = (_deckSelIdx == idx);
                    _deckExtraBtns[k].Text = "EXTRA " + (idx + 1) + ": " + t.Label + " [" + t.Kind + "]";
                    _deckExtraBtns[k].FillColor = sel ? cols[k] : _th.NeutralBtn;
                    _deckExtraBtns[k].InkColor = sel ? Color.FromArgb(17, 17, 17) : _th.Text;
                    _deckExtraBtns[k].BorderColor = _th.Border;
                    _deckExtraBtns[k].ShadowColor = _th.Shadow;
                    _deckExtraBtns[k].Invalidate();
                }
            }
        }

        private void SelectDeckTile(int idx)
        {
            if (idx == 100 || idx == 101)
            {
                _deckSelIdx = idx;
                bool isLeft = (idx == 100);
                string cur = isLeft ? _deckLStickDial : _deckRStickDial;
                _cardDeckEdit.HeaderText = "ANALOG STICK DIAL — " + (isLeft ? "L-STICK" : "R-STICK");
                _cardDeckEdit.Invalidate();
                _deckDialTitleLbl.Text = isLeft ? "LEFT ANALOG STICK (L-STICK)" : "RIGHT ANALOG STICK (R-STICK)";
                _deckDialModeBox.SelectedIndex = DialCodeToIndex(cur);
                _deckDialDescLbl.Text = DialDescription(cur);
                _deckMacroPanel.Visible = false;
                _deckDialPanel.Visible = true;
                RefreshDeckGridUI();
                return;
            }
            if (idx < 0 || idx >= _deckTiles.Count) return;
            _deckSelIdx = idx;
            DeckTile t = _deckTiles[idx];
            _cardDeckEdit.HeaderText = "MACRO EDITOR — " + DeckControlName(idx);
            _cardDeckEdit.Invalidate();
            _deckLabelBox.Text = t.Label;
            _deckSubBox.Text = t.Sub;
            _deckKindBox.SelectedIndex = t.Kind.Equals("MACRO", StringComparison.OrdinalIgnoreCase) ? 0
                                       : t.Kind.Equals("MEDIA", StringComparison.OrdinalIgnoreCase) ? 2
                                       : t.Kind.Equals("APP", StringComparison.OrdinalIgnoreCase) ? 3 : 1;
            _deckValBox.Text = t.Value;
            _deckDialPanel.Visible = false;
            _deckMacroPanel.Visible = true;
            RefreshDeckGridUI();
        }

        private void ApplyDeckDialToStick()
        {
            if (_deckSelIdx != 100 && _deckSelIdx != 101) return;
            int sel = _deckDialModeBox.SelectedIndex;
            if (sel < 0 || sel >= _deckDialCodes.Length) sel = 0;
            string code = _deckDialCodes[sel];
            if (_deckSelIdx == 100) _deckLStickDial = code;
            else _deckRStickDial = code;
            RefreshDeckGridUI();
            _deckStatusLbl.Text = "Set " + (_deckSelIdx == 100 ? "L-STICK" : "R-STICK") + " to " + _deckDialNames[sel] + ". Click [SAVE & SYNC] to push.";
        }

        private void ApplyDeckEditorToTile()
        {
            if (_deckSelIdx == 100 || _deckSelIdx == 101) { ApplyDeckDialToStick(); return; }
            if (_deckSelIdx < 0 || _deckSelIdx >= _deckTiles.Count) return;
            DeckTile t = _deckTiles[_deckSelIdx];
            t.Label = _deckLabelBox.Text.Replace("|", "/").Trim();
            t.Sub = _deckSubBox.Text.Replace("|", "/").Trim();
            if (string.IsNullOrEmpty(t.Label)) t.Label = "TILE " + (_deckSelIdx + 1);
            t.Kind = _deckKindBox.SelectedIndex == 0 ? "MACRO"
                   : (_deckKindBox.SelectedIndex == 2 ? "MEDIA"
                   : (_deckKindBox.SelectedIndex == 3 ? "APP" : "KEY"));
            t.Value = _deckValBox.Text.Replace("\r", " ").Replace("\n", " ").Replace("|", "/").Trim();
            RefreshDeckGridUI();
            _deckStatusLbl.Text = "Updated " + DeckControlName(_deckSelIdx) + ". Click [SAVE & SYNC] to push to device.";
        }

        private string SerializeDeckIni()
        {
            var sb = new System.Text.StringBuilder();
            sb.AppendLine("# Project Arcadia Stream Deck Macros (AutoHotkey-style)");
            sb.AppendLine("# Format: Label|Subtitle|MACRO|<step ; step ; ...>");
            sb.AppendLine("#     or: Label|Subtitle|KEY|<modHex>|<hidHex>");
            sb.AppendLine("#     or: Label|Subtitle|MEDIA|<usageHex>");
            sb.AppendLine("# DIAL|LSTICK|" + _deckLStickDial);
            sb.AppendLine("# DIAL|RSTICK|" + _deckRStickDial);
            foreach (DeckTile t in _deckTiles)
            {
                if (t.Kind == "MACRO")
                    sb.AppendLine(t.Label + "|" + t.Sub + "|MACRO|" + t.Value);
                else if (t.Kind == "MEDIA")
                    sb.AppendLine(t.Label + "|" + t.Sub + "|MEDIA|" + t.Value);
                else if (t.Kind == "APP")
                    sb.AppendLine(t.Label + "|" + t.Sub + "|APP|" + t.Value);
                else
                {
                    string[] parts = t.Value.Split(new[] { ' ', '|', ',' }, StringSplitOptions.RemoveEmptyEntries);
                    string mod = parts.Length > 0 ? parts[0] : "0x00";
                    string code = parts.Length > 1 ? parts[1] : "0x00";
                    sb.AppendLine(t.Label + "|" + t.Sub + "|KEY|" + mod + "|" + code);
                }
            }
            return sb.ToString();
        }

        private void LoadDeckIniFromDevice()
        {
            string path = null;
            if (!string.IsNullOrEmpty(_detectedSdRoot))
            {
                string sp = Path.Combine(_detectedSdRoot, "deck.ini");
                if (File.Exists(sp)) path = sp;
            }
            if (path == null)
            {
                string lp = Path.Combine(_exeDir, "deck.ini");
                if (File.Exists(lp)) path = lp;
            }
            if (_deckTargetLbl != null)
            {
                _deckTargetLbl.Text = !string.IsNullOrEmpty(_detectedSdRoot)
                    ? "Target: SD Card (" + _detectedSdRoot + "\\deck.ini)"
                    : (_detectedMtp ? "Target: USB MTP (Arcadia OS\\Games\\deck.ini)" : "Click any button or analog stick on the R36S to map it.");
            }
            if (path == null) return;
            try
            {
                InitDefaultDeckTiles();
                _deckLStickDial = "VOL";
                _deckRStickDial = "MOUSE";
                int i = 0;
                foreach (string raw in File.ReadAllLines(path))
                {
                    string ln = raw.Trim();
                    if (ln.StartsWith("# DIAL|", StringComparison.OrdinalIgnoreCase))
                    {
                        string[] dp = ln.Substring(2).Trim().Split('|');
                        if (dp.Length >= 3)
                        {
                            string which = dp[1].Trim().ToUpperInvariant();
                            string mode = _deckDialCodes[DialCodeToIndex(dp[2].Trim())];
                            if (which == "LSTICK") _deckLStickDial = mode;
                            else if (which == "RSTICK") _deckRStickDial = mode;
                        }
                        continue;
                    }
                    if (i >= 12) continue;
                    if (ln.Length == 0 || ln.StartsWith("#")) continue;
                    string[] parts = ln.Split('|');
                    if (parts.Length < 4) continue;
                    string kind = parts[2].Trim().ToUpperInvariant();
                    if (kind == "MACRO")
                        _deckTiles[i] = new DeckTile { Label = parts[0].Trim(), Sub = parts[1].Trim(), Kind = "MACRO", Value = parts[3].Trim() };
                    else if (kind == "MEDIA")
                        _deckTiles[i] = new DeckTile { Label = parts[0].Trim(), Sub = parts[1].Trim(), Kind = "MEDIA", Value = parts[3].Trim() };
                    else if (kind == "APP")
                        _deckTiles[i] = new DeckTile { Label = parts[0].Trim(), Sub = parts[1].Trim(), Kind = "APP", Value = parts[3].Trim() };
                    else if (parts.Length >= 5)
                        _deckTiles[i] = new DeckTile { Label = parts[0].Trim(), Sub = parts[1].Trim(), Kind = "KEY", Value = parts[3].Trim() + " " + parts[4].Trim() };
                    else continue;
                    i++;
                }
                SelectDeckTile(_deckSelIdx);
                _deckStatusLbl.Text = "Loaded " + i + " button(s) + stick dials from " + path;
            }
            catch (Exception ex) { _deckStatusLbl.Text = "Load failed: " + ex.Message; }
        }

        private void SaveDeckIniToDevice()
        {
            ApplyDeckEditorToTile();
            string ini = SerializeDeckIni();
            try
            {
                string localCopy = Path.Combine(_exeDir, "deck.ini");
                File.WriteAllText(localCopy, ini, new System.Text.UTF8Encoding(false));
                if (!string.IsNullOrEmpty(_detectedSdRoot))
                {
                    string sp = Path.Combine(_detectedSdRoot, "deck.ini");
                    File.WriteAllText(sp, ini, new System.Text.UTF8Encoding(false));
                    _deckStatusLbl.Text = "Synced deck.ini to SD Card: " + sp;
                    Log("[Deck] Saved " + sp);
                }
                else if (_detectedMtp)
                {
                    CopyFileToMtpStorage(localCopy, "Games", "");
                    _deckStatusLbl.Text = "Synced deck.ini over USB MTP (Games\\deck.ini).";
                    Log("[Deck] Synced deck.ini over USB MTP.");
                }
                else
                {
                    _deckStatusLbl.Text = "Saved locally to " + localCopy + " (copy to SD:\\nzeus\\games\\deck.ini).";
                    Log("[Deck] Saved local backup " + localCopy);
                }
            }
            catch (Exception ex) { _deckStatusLbl.Text = "Save failed: " + ex.Message; }
        }

        private Panel BuildGuidePage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };
            TableLayoutPanel grid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, RowCount = 2 };
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            grid.RowStyles.Add(new RowStyle(SizeType.Percent, 50f));
            grid.RowStyles.Add(new RowStyle(SizeType.Percent, 50f));

            _cardGuideSteps = new NeoCard { Dock = DockStyle.Fill, HeaderText = "INSTALL, UPDATE & STORE", Margin = new Padding(2, 0, 6, 8) };
            _guideStepsBox = MakeInfoBox(
                "FIRST-TIME / REINSTALL:\r\n" +
                "1. Download nzroot.img.gz & nzdata.img from GitHub Releases\r\n" +
                "   into card\\nzeus\\ (extract nzroot.img.gz for full install).\r\n" +
                "2. Existing R36S card: [Install / Reinstall OS].\r\n" +
                "   Blank microSD card: [New Blank SD Card].\r\n\r\n" +
                "SAFE UPDATE (NO DATA LOST):\r\n" +
                "- Click [Update OS (Keep Data)]. Downloads nzroot.img.gz,\r\n" +
                "  verifies SHA-256, and keeps ROMs, saves, videos & photos.\r\n\r\n" +
                "STORE TAB (NATIVE GAMES & CORES):\r\n" +
                "- Open the STORE tab to install pure-C native MIPS games\r\n" +
                "  and extra Libretro cores directly to SD or USB MTP.\r\n" +
                "- New cores load from /sdcard/nzeus/games/cores/ without reflashing!"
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
                "- L1 / R1            Cycle active consoles + Native C + Java + Favs\r\n" +
                "- L1 + R1            Jump directly to Favorites\r\n" +
                "- SELECT + L1        PNG screenshot -> pictures\\Screenshots\\\r\n" +
                "- SELECT + START     Save & exit game (also exits Native C ports)\r\n" +
                "- Vol +/- (hold)     Volume +-10% | Quick 2x Vol- = Mute\r\n" +
                "- FN + Vol +/-       Brightness +-10% (hold to repeat)\r\n" +
                "- HOME > Y           Quick Resume last played game\r\n" +
                "- Music (iPod UI)    L-Stick L/R or L2/R2 Seek | L1/R1 Track | A Play\r\n" +
                "- Music / Settings   X (or Audio Output) toggles Speaker / Headphones\r\n" +
                "- Settings > Display Wallpaper Style: Fit (Full) or Fill (Crop)\r\n" +
                "- Dock > Browser     Offline saved web reader (WEB tab)\r\n" +
                "- Dock > Controller  Xbox 360 XInput (045E:028E) + Macro Deck (FN+START)\r\n" +
                "- In Emulators       FN+R2 = Fast-Forward (1.5x..3x), FN+L2 = Slower (min 1x)\r\n" +
                "- Settings > USB     PC 2nd Screen (640x480 USB mirror via SCREEN tab)\r\n" +
                "- Power tap / Hold   s2idle sleep / red slide to power off"
            );
            _cardGuideKeys.Controls.Add(_guideKeysBox);

            _cardGuideSystems = new NeoCard { Dock = DockStyle.Fill, HeaderText = "SUPPORTED SYSTEMS & ROM FOLDERS", Margin = new Padding(2, 4, 2, 0) };
            _guideSysBox = MakeInfoBox(
                "ROM root: <SD>\\nzeus\\games\\roms\\   |   Cores: <SD>\\nzeus\\games\\cores\\   |   Covers: <SD>\\nzeus\\games\\covers\\\r\n\r\n" +
                "  GBA / GBC / GB   gba\\  gbc\\  gb\\           .gba  .gbc  .gb                     gpSP / Gambatte (built-in)\r\n" +
                "  NES / SNES       nes\\  snes\\                .nes  .sfc  .smc                    FCEUmm / Snes9x 2005 (built-in)\r\n" +
                "  MD / SMS / GG    megadrive\\ mastersystem\\ gamegear\\  .md .bin .sms .gg .sg    Genesis Plus GX (built-in)\r\n" +
                "  PlayStation 1    psx\\                       .cue (+ .bin), .chd, .pbp, .iso     nzeus-pcsx (built-in)\r\n" +
                "  PC Engine/TG-16  pce\\                       .pce, .cue, .chd                    mednafen_pce_fast (Store)\r\n" +
                "  Atari 2600/7800  atari2600\\  atari7800\\     .a26, .a78, .bin                    stella2014 / prosystem (Store)\r\n" +
                "  WonderSwan       wonderswan\\                .ws, .wsc                           mednafen_wswan (Store)\r\n" +
                "  Arcade           arcade\\                    .zip                                mame2000 (Store)\r\n" +
                "  PICO-8 / TIC-80  pico8\\                     .p8, .png, .tic                     fake08 / tic80 (Store)\r\n" +
                "  Native C Ports   native\\                    .arc, .sh, .elf                     Direct MIPS execution (Store)\r\n" +
                "  Java ME (J2ME)   java\\                      .jar, .jad                          Tab ready (128 MB RAM limit)"
            );
            _cardGuideSystems.Controls.Add(_guideSysBox);

            grid.Controls.Add(_cardGuideSteps, 0, 0);
            grid.Controls.Add(_cardGuideKeys, 1, 0);
            grid.Controls.Add(_cardGuideSystems, 0, 1);
            grid.SetColumnSpan(_cardGuideSystems, 2);
            p.Controls.Add(grid);
            return p;
        }

        private Panel BuildN64LabPage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };
            TableLayoutPanel split = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, RowCount = 1 };
            split.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            split.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));

            // Left card: 3-Step Local Flow (zero toggles, zero upload)
            _cardN64Rom = new NeoCard { HeaderText = "E3100 N64 LAB  |  3-STEP PIPELINE", Dock = DockStyle.Fill, Margin = new Padding(0, 0, 8, 0), Padding = new Padding(14, 42, 14, 14) };
            _n64DeviceLbl = new Label { Location = new Point(16, 44), Size = new Size(458, 40), Font = new Font("Segoe UI", 8.4f, FontStyle.Bold), Text = "" };
            _n64PickBtn = new NeoButton { Text = "1. PICK LOCAL N64 ROM (.z64 / .v64 / .n64 / .zip)", Location = new Point(16, 90), Size = new Size(458, 44), Font = new Font("Segoe UI", 8.8f, FontStyle.Bold) };
            _n64PickBtn.Click += (s, e) => PickAndInspectN64Rom();

            _n64RomInfoLbl = new Label
            {
                Location = new Point(16, 142), Size = new Size(458, 174),
                Font = new Font("Consolas", 8.3f, FontStyle.Regular),
                Text = "No ROM loaded.\r\n\r\nDrop in your N64 ROM here (.z64 / .v64 / .n64 / .zip):\r\n- Normalizes byte order (.v64/.n64 -> canonical .z64)\r\n- Verifies header, CRC1/CRC2, Game Code, SHA-1 & SHA-256\r\n- Checks E3100 128 MB RAM budget & pixel ratio\r\n- Prepares dual-res profile (320x240 default / 240x180 toggle)\r\n- Downloads 200x200 box art & syncs prepared files to SD\r\n\r\nLocal-only prep — zero ROM files are uploaded."
            };
            _n64BudgetLbl = new Label { Location = new Point(16, 322), Size = new Size(458, 60), Font = new Font("Segoe UI", 8.4f, FontStyle.Bold), Text = "RAM / Pixel budget: load a ROM to calculate." };
            _n64StatusLbl = new Label { Location = new Point(16, 388), Size = new Size(458, 56), Font = new Font("Segoe UI", 8.2f, FontStyle.Regular), Text = "Status: Ready (offline, local-only)." };

            _n64PrepareBtn = new NeoButton { Text = "2. PREPARE + COVER", Location = new Point(16, 452), Size = new Size(224, 46), Font = new Font("Segoe UI", 8.6f, FontStyle.Bold) };
            _n64SyncBtn = new NeoButton { Text = "3. SYNC TO SD CARD", Location = new Point(250, 452), Size = new Size(224, 46), Font = new Font("Segoe UI", 8.6f, FontStyle.Bold) };
            _n64OpenDirBtn = new NeoButton { Text = "OPEN BUILD FOLDER", Location = new Point(16, 506), Size = new Size(458, 36), Font = new Font("Segoe UI", 8.2f, FontStyle.Bold) };
            _n64PrepareBtn.Click += (s, e) => { ExportN64Recipe(); FetchN64CoverAsync(); };
            _n64SyncBtn.Click += (s, e) => SyncN64ToSd();
            _n64OpenDirBtn.Click += (s, e) =>
            {
                string dir = string.IsNullOrEmpty(_n64OutDir) ? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "Arcadia-N64-Builds") : _n64OutDir;
                Directory.CreateDirectory(dir);
                Process.Start("explorer.exe", dir);
            };
            _cardN64Rom.Controls.AddRange(new Control[] { _n64DeviceLbl, _n64PickBtn, _n64RomInfoLbl, _n64BudgetLbl, _n64StatusLbl, _n64PrepareBtn, _n64SyncBtn, _n64OpenDirBtn });

            // Right card: Fixed MAXIMUM E3100 Optimizations (no user toggles!)
            _cardN64Opt = new NeoCard { HeaderText = "LOCKED MAXIMUM E3100 OPTIMIZATIONS", Dock = DockStyle.Fill, Margin = new Padding(8, 0, 0, 0), Padding = new Padding(14, 42, 14, 14) };
            _n64MaxOptLbl = new Label
            {
                Location = new Point(16, 46), Size = new Size(458, 304),
                Font = new Font("Consolas", 7.9f, FontStyle.Regular),
                Text =
                    "All E3100 optimizations locked ON (max speed on 128 MB MIPS):\r\n\r\n" +
                    "  [ON] 3D render:      320x240 default (live toggle -> 240x180)\r\n" +
                    "  [ON] Split-layer UI: Direct native 640x480 text (zero scale pass)\r\n" +
                    "  [ON] Text font:      Bold 1px-outlined bitmap font (crisp text)\r\n" +
                    "  [ON] Dual textures:  BOTH 32x32 (320p) & 16x16 (240p) RGB565\r\n" +
                    "  [ON] Far-clip dist:  50% draw-only (collision & logic stay intact)\r\n" +
                    "  [ON] Models/LOD:     Force lowest-poly LOD meshes up close\r\n" +
                    "  [ON] Effects:        No shadows, AA, bilinear, fog or persp div\r\n" +
                    "  [ON] Cutscenes/FMV:  320x240 15fps / skip optional intros\r\n" +
                    "  [ON] Asset strip:    Drop unused languages, audio & mipmaps\r\n" +
                    "  [ON] Audio:          11 kHz mono (pre-resampled, integer mixer)\r\n" +
                    "  [ON] Frameskip:      Auto (max skip 2), decoupled audio clock\r\n" +
                    "  [ON] FPS / Compile:  24 FPS default (dynamic 15/20/24/30) | -O3\r\n" +
                    "  [ON] Memory:         SD asset streaming when ROM > 16 MB\r\n\r\n" +
                    "LIMITATIONS (v2.1.7.8): Prepares, verifies, fetches cover & syncs to\r\n" +
                    "SD. Phase 1 gfx_sw_fbdev.c core passes tests; runnable .arc still\r\n" +
                    "awaits n64-fast3d-engine + decomp/N64Recomp wiring."
            };
            _n64ProgBar = new ProgressBar
            {
                Location = new Point(16, 356), Size = new Size(458, 18),
                Minimum = 0, Maximum = 100, Value = 0, Style = ProgressBarStyle.Continuous
            };
            _n64TermBox = new RichTextBox
            {
                Location = new Point(16, 380), Size = new Size(458, 162),
                ReadOnly = true, BorderStyle = BorderStyle.FixedSingle,
                Font = new Font("Consolas", 8.0f, FontStyle.Regular),
                BackColor = Color.FromArgb(14, 17, 22),
                ForeColor = Color.FromArgb(134, 239, 172),
                Text = "[ready] N64 LAB pipeline initialized (local-only, offline).\n"
            };
            _cardN64Opt.Controls.Add(_n64MaxOptLbl);
            _cardN64Opt.Controls.Add(_n64ProgBar);
            _cardN64Opt.Controls.Add(_n64TermBox);

            split.Controls.Add(_cardN64Rom, 0, 0);
            split.Controls.Add(_cardN64Opt, 1, 0);
            p.Controls.Add(split);
            return p;
        }

        private void RefreshN64DeviceBanner()
        {
            if (_n64DeviceLbl == null) return;
            DeviceProfile d = ActiveDevice();
            if (d.Arch == "mipsel")
                _n64DeviceLbl.Text = "ACTIVE: " + d.Name + " (GPU-less 900 MHz MIPS 74Kc).\r\nAll max optimizations locked ON automatically (~68 MB usable RAM).";
            else
                _n64DeviceLbl.Text = "NOTE: Active device is " + d.Arch.ToUpper() + " (has GPU). Use STORE -> Emulators\r\n(cores-v1) for N64 instead. This Lab targets HiChip E3100 (MIPS).";
        }

        private void UpdateN64Budget()
        {
            if (_n64BudgetLbl == null) return;
            int romMb = (_n64RomBytes != null) ? Math.Max(1, (int)Math.Ceiling(_n64RomBytes.Length / (1024.0 * 1024.0))) : 0;
            int estRam = 10 + 2 + 2 + (romMb > 0 ? Math.Min(romMb, 16) : 8);
            string ramVerdict = estRam <= 56 ? "OK" : (estRam <= 68 ? "TIGHT" : "SD STREAMING");
            _n64BudgetLbl.Text =
                "3D pixels: 320x240 default (4.0x fewer px, live toggle -> 240x180)\r\n" +
                "Est. runtime RAM (dual-res tex): ~" + estRam + " MB / ~68 MB free [" + ramVerdict + "]" +
                (romMb > 16 ? "\r\nROM is " + romMb + " MB -> SD asset streaming enabled in recipe." : "");
        }

        private static string BytesToHex(byte[] b)
        {
            var sb = new System.Text.StringBuilder(b.Length * 2);
            for (int i = 0; i < b.Length; i++) sb.Append(b[i].ToString("x2"));
            return sb.ToString();
        }

        private void N64Log(string line, int progress = -1)
        {
            Action apply = () =>
            {
                if (_n64ProgBar != null && progress >= 0)
                    _n64ProgBar.Value = Math.Max(0, Math.Min(100, progress));
                if (_n64TermBox != null)
                {
                    _n64TermBox.AppendText("[" + DateTime.Now.ToString("HH:mm:ss") + "] " + line + "\n");
                    _n64TermBox.SelectionStart = _n64TermBox.TextLength;
                    _n64TermBox.ScrollToCaret();
                }
            };
            if (InvokeRequired) SafeUi(apply); else apply();
        }

        private void PickAndInspectN64Rom()
        {
            using (OpenFileDialog ofd = new OpenFileDialog())
            {
                ofd.Title = "Select a local N64 ROM (.z64, .v64, .n64, or .zip)";
                ofd.Filter = "N64 ROMs (*.z64;*.v64;*.n64;*.zip)|*.z64;*.v64;*.n64;*.zip|All files (*.*)|*.*";
                if (ofd.ShowDialog(this) != DialogResult.OK) return;
                try
                {
                    N64Log("Opening: " + Path.GetFileName(ofd.FileName), 10);
                    byte[] raw = null;
                    string ext = Path.GetExtension(ofd.FileName).ToLowerInvariant();
                    if (ext == ".zip")
                    {
                        using (var z = System.IO.Compression.ZipFile.OpenRead(ofd.FileName))
                        {
                            System.IO.Compression.ZipArchiveEntry hit = null;
                            foreach (var e in z.Entries)
                            {
                                string ee = Path.GetExtension(e.Name).ToLowerInvariant();
                                if (ee == ".z64" || ee == ".v64" || ee == ".n64") { hit = e; break; }
                            }
                            if (hit == null) throw new Exception("No .z64 / .v64 / .n64 ROM found inside this ZIP.");
                            if (hit.Length > 96L * 1024 * 1024) throw new Exception("ROM entry exceeds 96 MB safety limit.");
                            using (var s = hit.Open())
                            using (var ms = new MemoryStream()) { s.CopyTo(ms); raw = ms.ToArray(); }
                        }
                    }
                    else
                    {
                        var fi = new FileInfo(ofd.FileName);
                        if (fi.Length > 96L * 1024 * 1024) throw new Exception("ROM file exceeds 96 MB safety limit.");
                        raw = File.ReadAllBytes(ofd.FileName);
                    }
                    if (raw.Length < 0x1000) throw new Exception("File is too small to be an N64 ROM.");

                    // Detect endianness & normalize in-place to canonical Big-Endian .z64
                    N64Log("Read " + (raw.Length / (1024.0 * 1024.0)).ToString("0.00") + " MB. Checking byte order...", 35);
                    if (raw[0] == 0x80 && raw[1] == 0x37 && raw[2] == 0x12 && raw[3] == 0x40)
                    {
                        _n64Fmt = "Big-Endian (.z64 — native)";
                    }
                    else if (raw[0] == 0x37 && raw[1] == 0x80 && raw[2] == 0x40 && raw[3] == 0x12)
                    {
                        _n64Fmt = "Byte-swapped (.v64 -> normalized to .z64)";
                        for (int i = 0; i + 1 < raw.Length; i += 2) { byte t = raw[i]; raw[i] = raw[i + 1]; raw[i + 1] = t; }
                    }
                    else if (raw[0] == 0x40 && raw[1] == 0x12 && raw[2] == 0x37 && raw[3] == 0x80)
                    {
                        _n64Fmt = "Little-Endian (.n64 -> normalized to .z64)";
                        for (int i = 0; i + 3 < raw.Length; i += 4)
                        {
                            byte a = raw[i], b = raw[i + 1];
                            raw[i] = raw[i + 3]; raw[i + 1] = raw[i + 2];
                            raw[i + 2] = b; raw[i + 3] = a;
                        }
                    }
                    else
                    {
                        throw new Exception("Unrecognized N64 header magic: " + raw[0].ToString("X2") + " " + raw[1].ToString("X2") + " " + raw[2].ToString("X2") + " " + raw[3].ToString("X2"));
                    }

                    _n64RomBytes = raw;
                    _n64SrcPath = ofd.FileName;
                    _n64Crc1 = ((uint)raw[0x10] << 24) | ((uint)raw[0x11] << 16) | ((uint)raw[0x12] << 8) | raw[0x13];
                    _n64Crc2 = ((uint)raw[0x14] << 24) | ((uint)raw[0x15] << 16) | ((uint)raw[0x16] << 8) | raw[0x17];
                    _n64Title = System.Text.Encoding.ASCII.GetString(raw, 0x20, 20).Trim('\0', ' ');
                    _n64Code = System.Text.Encoding.ASCII.GetString(raw, 0x3B, 4).Trim('\0', ' ');
                    char regCh = (char)raw[0x3E];
                    _n64Region = regCh == 'E' ? "USA (NTSC)" : (regCh == 'J' ? "Japan (NTSC)" : (regCh == 'P' ? "Europe (PAL)" : ("0x" + raw[0x3E].ToString("X2"))));
                    _n64RomVer = raw[0x3F];
                    N64Log("Format: " + _n64Fmt + " | Header: " + _n64Title + " (" + _n64Code + ")", 60);
                    N64Log("Computing SHA-1 and SHA-256...", 80);
                    using (var s1 = System.Security.Cryptography.SHA1.Create()) _n64Sha1 = BytesToHex(s1.ComputeHash(raw));
                    using (var s2 = System.Security.Cryptography.SHA256.Create()) _n64Sha256 = BytesToHex(s2.ComputeHash(raw));
                    _n64IsSm64Us = (_n64Sha1 == "9bef1128717f958171a4afac3ed78ee2bb4e86ce");

                    string compat = _n64IsSm64Us
                        ? "PROFILE MATCH: Super Mario 64 (US) — sm64-port recipe READY\r\n(Requires gfx_sw_fbdev.c software Fast3D to build runnable .arc)"
                        : "NO DECOMP/RECOMP PROFILE YET (awaiting per-game N64Recomp\r\nsymbol config + software Fast3D backend; preset & cover work)";

                    _n64RomInfoLbl.Text =
                        "Title:    " + _n64Title + "\r\n" +
                        "Code:     " + _n64Code + "   |   Region: " + _n64Region + "   |   Rev: 1." + _n64RomVer + "\r\n" +
                        "Size:     " + (raw.Length / (1024.0 * 1024.0)).ToString("0.00") + " MB   |   CRC: " + _n64Crc1.ToString("X8") + "-" + _n64Crc2.ToString("X8") + "\r\n" +
                        "Format:   " + _n64Fmt + "\r\n" +
                        "SHA-1:    " + _n64Sha1 + "\r\n" +
                        "SHA-256:  " + _n64Sha256.Substring(0, 32) + "...\r\n\r\n" +
                        compat;
                    _n64StatusLbl.Text = "Status: ROM loaded locally (" + _n64Title + "). Click [2. PREPARE + COVER].";
                    UpdateN64Budget();
                    N64Log("Verified SHA-1: " + _n64Sha1, 100);
                    N64Log(_n64IsSm64Us ? "Match: Super Mario 64 (US) sm64-port recipe ready." : "No decomp/recomp profile yet for " + _n64Code + " (max-opt recipe & cover ready).", 100);
                    Log("[N64 LAB] Inspected " + _n64Title + " (" + _n64Code + "), SHA-1=" + _n64Sha1);
                }
                catch (Exception ex)
                {
                    _n64StatusLbl.Text = "Error: " + ex.Message;
                    MessageBox.Show(ex.Message, "N64 ROM Inspector", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                }
            }
        }

        private string GetN64OutDir()
        {
            string rawName = string.IsNullOrWhiteSpace(_n64Code) ? (_n64Title ?? "unknown") : (_n64Code + "_" + (_n64Title ?? ""));
            foreach (char c in Path.GetInvalidFileNameChars()) rawName = rawName.Replace(c, '_');
            rawName = rawName.Replace(' ', '_').Trim('_');
            if (string.IsNullOrEmpty(rawName)) rawName = "n64_rom";
            string dir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "Arcadia-N64-Builds", rawName);
            Directory.CreateDirectory(dir);
            _n64OutDir = dir;
            return dir;
        }

        private void ExportN64Recipe()
        {
            if (_n64RomBytes == null)
            {
                MessageBox.Show("Open a local N64 ROM first.", "N64 Lab", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            try
            {
                string dir = GetN64OutDir();
                string slug = Path.GetFileName(dir);
                string z64Path = Path.Combine(dir, slug + ".z64");
                N64Log("Writing normalized .z64 -> " + slug + ".z64", 20);
                File.WriteAllBytes(z64Path, _n64RomBytes);
                N64Log("Generating max-opt arcadia-n64-profile.ini (320x240 default / 240x180 toggle, 24 FPS)...", 45);

                string ini =
                    "[rom]\n" +
                    "title=" + _n64Title + "\n" +
                    "game_code=" + _n64Code + "\n" +
                    "region=" + _n64Region + "\n" +
                    "crc=" + _n64Crc1.ToString("X8") + "-" + _n64Crc2.ToString("X8") + "\n" +
                    "size_bytes=" + _n64RomBytes.Length + "\n" +
                    "sha1=" + _n64Sha1 + "\n" +
                    "sha256=" + _n64Sha256 + "\n" +
                    "profile=" + (_n64IsSm64Us ? "sm64-us-decomp" : "pending-n64recomp-config") + "\n\n" +
                    "[e3100_build]\n" +
                    "arch=mipsel-linux-gnueabihf\n" +
                    "preset=max_optimizations_locked\n" +
                    "cflags=-O3 -march=mips32r2 -mtune=74kc -mhard-float -ffast-math -flto\n" +
                    "render_3d=320x240\n" +
                    "render_3d_alt=240x180\n" +
                    "render_3d_live_toggle=1\n" +
                    "render_format=RGB565\n" +
                    "split_layer_text_640x480=1\n" +
                    "bold_outlined_bitmap_font=1\n" +
                    "texture_scales=0.5,0.25\n" +
                    "texture_dual_pack=1\n" +
                    "far_clip_draw_only=0.5\n" +
                    "force_low_poly_lod=1\n" +
                    "disable_heavy_fx=1\n" +
                    "downscale_fmv=1\n" +
                    "strip_unused_languages=1\n" +
                    "audio_hz=11025\n" +
                    "audio_channels=1\n" +
                    "frameskip=auto:2\n" +
                    "fps_cap=24\n" +
                    "fps_dynamic_steps=15,20,24,30\n" +
                    "asset_streaming=" + (_n64RomBytes.Length > 16 * 1024 * 1024 ? "1" : "0") + "\n";

                string iniPath = Path.Combine(dir, "arcadia-n64-profile.ini");
                File.WriteAllText(iniPath, ini, new System.Text.UTF8Encoding(false));
                N64Log("Wrote arcadia-n64-profile.ini", 60);

                if (_n64IsSm64Us)
                {
                    string sh =
                        "#!/bin/sh\n" +
                        "# Project Arcadia E3100 Super Mario 64 (US) local build recipe (MAX OPTIMIZATIONS)\n" +
                        "# User supplies baserom.us.z64 locally; zero copyrighted assets in repo.\n" +
                        "# NOTE: Requires wiring src/n64-lab/gfx_sw_fbdev.c (320x240 default / 240x180 toggle,\n" +
                        "# direct 640x480 crisp text, dynamic 24 FPS cap) into n64-fast3d-engine + sm64-port.\n" +
                        "set -eu\n" +
                        "echo \"Normalized ROM: " + slug + ".z64 (SHA-1 verified)\"\n" +
                        "echo \"Profile:        arcadia-n64-profile.ini (dual-res textures, 24 FPS dynamic)\"\n" +
                        "echo \"Target flags:   -O3 -march=mips32r2 -mtune=74kc -mhard-float -ffast-math -flto\"\n" +
                        "echo \"Render 3D:      320x240 default <-> 240x180 live toggle | Text: 640x480 | Audio: 11kHz mono\"\n";
                    File.WriteAllText(Path.Combine(dir, "build-e3100-sm64.sh"), sh, new System.Text.UTF8Encoding(false));
                }

                _n64StatusLbl.Text = "Prepared max-opt .z64 + recipe in:\r\n" + dir + " (fetching 200x200 cover...)";
                Log("[N64 LAB] Prepared max-opt recipe -> " + dir);
            }
            catch (Exception ex)
            {
                _n64StatusLbl.Text = "Export error: " + ex.Message;
            }
        }

        private void SyncN64ToSd()
        {
            if (string.IsNullOrEmpty(_n64OutDir) || !Directory.Exists(_n64OutDir))
            {
                if (_n64RomBytes == null)
                {
                    MessageBox.Show("Pick a local N64 ROM and click [2. PREPARE + COVER] first.", "N64 Lab", MessageBoxButtons.OK, MessageBoxIcon.Information);
                    return;
                }
                ExportN64Recipe();
            }
            try
            {
                DetectTargetAsync();
                if (string.IsNullOrEmpty(_detectedSdRoot) || !Directory.Exists(Path.Combine(_detectedSdRoot, "nzeus", "games")))
                {
                    MessageBox.Show("No mounted Project Arcadia SD card detected.\r\n\r\nFor HiChip E3100, run Open Card (Mount) on the ACTIONS tab first, then click [3. SYNC TO SD CARD].\r\n\r\nYour prepared files are safely stored at:\r\n" + _n64OutDir, "SD Card Not Mounted", MessageBoxButtons.OK, MessageBoxIcon.Information);
                    return;
                }
                string slug = Path.GetFileName(_n64OutDir);
                string dstDir = Path.Combine(_detectedSdRoot, "nzeus", "games", "roms", "n64-lab", slug);
                Directory.CreateDirectory(dstDir);
                string[] files = Directory.GetFiles(_n64OutDir);
                int copied = 0;
                N64Log("Syncing " + files.Length + " file(s) to SD card (" + _detectedSdRoot + ")...", 10);
                foreach (string f in files)
                {
                    string name = Path.GetFileName(f);
                    if (name == "cover-200x200.png")
                    {
                        string covDir = Path.Combine(_detectedSdRoot, "nzeus", "games", "covers", "n64");
                        Directory.CreateDirectory(covDir);
                        File.Copy(f, Path.Combine(covDir, slug + ".png"), true);
                        N64Log("  -> covers\\n64\\" + slug + ".png", 10 + (int)(85.0 * (copied + 1) / Math.Max(1, files.Length)));
                    }
                    else
                    {
                        File.Copy(f, Path.Combine(dstDir, name), true);
                        N64Log("  -> roms\\n64-lab\\" + slug + "\\" + name, 10 + (int)(85.0 * (copied + 1) / Math.Max(1, files.Length)));
                    }
                    copied++;
                }
                _n64StatusLbl.Text = "Synced " + copied + " prepared file(s) to SD (n64-lab\\" + slug + "\\).\r\nNote: runnable .arc compiler backend is still pending.";
                N64Log("Sync complete (" + copied + " file(s)).", 100);
                Log("[N64 LAB] Synced " + copied + " file(s) -> " + dstDir);
            }
            catch (Exception ex)
            {
                _n64StatusLbl.Text = "Sync error: " + ex.Message;
            }
        }

        private void FetchN64CoverAsync()
        {
            if (_n64RomBytes == null)
            {
                MessageBox.Show("Open a local N64 ROM first.", "N64 Lab", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            string guessTitle = _n64IsSm64Us ? "Super Mario 64 (USA)" : (Path.GetFileNameWithoutExtension(_n64SrcPath) ?? _n64Title);
            _n64StatusLbl.Text = "Fetching 200x200 box art for '" + guessTitle + "'...";
            N64Log("Querying Libretro Thumbnails for '" + guessTitle + "'...", 75);
            Task.Run(() =>
            {
                try
                {
                    string[] candidates = {
                        guessTitle,
                        guessTitle.Replace(" (USA)", "").Replace(" (Europe)", "").Replace(" (Japan)", "") + " (USA)",
                        _n64Title + " (USA)"
                    };
                    byte[] imgBytes = null;
                    string usedName = "";
                    using (WebClient wc = new WebClient())
                    {
                        wc.Headers.Add("User-Agent", "Project-Arcadia-Manager");
                        foreach (string cand in candidates)
                        {
                            string clean = cand.Replace("&", "_").Replace(":", "_").Replace("/", "_").Trim();
                            if (string.IsNullOrEmpty(clean)) continue;
                            string url = "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Nintendo_64/master/Named_Boxarts/" + Uri.EscapeDataString(clean) + ".png";
                            try { imgBytes = wc.DownloadData(url); usedName = clean; break; } catch { }
                        }
                    }
                    if (imgBytes == null) throw new Exception("No matching box art found on Libretro Thumbnails for '" + guessTitle + "'.");

                    string dir = GetN64OutDir();
                    string outPng = Path.Combine(dir, "cover-200x200.png");
                    using (var ms = new MemoryStream(imgBytes))
                    using (var srcBmp = new Bitmap(ms))
                    using (var dstBmp = new Bitmap(200, 200))
                    using (var g = Graphics.FromImage(dstBmp))
                    {
                        g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                        g.Clear(Color.Black);
                        float scale = Math.Min(200f / srcBmp.Width, 200f / srcBmp.Height);
                        int nw = (int)Math.Round(srcBmp.Width * scale);
                        int nh = (int)Math.Round(srcBmp.Height * scale);
                        g.DrawImage(srcBmp, (200 - nw) / 2, (200 - nh) / 2, nw, nh);
                        dstBmp.Save(outPng, ImageFormat.Png);
                    }
                    string extra = "";
                    if (!string.IsNullOrEmpty(_detectedSdRoot))
                    {
                        string sdCovDir = Path.Combine(_detectedSdRoot, "nzeus", "games", "covers", "n64");
                        if (Directory.Exists(Path.Combine(_detectedSdRoot, "nzeus", "games")))
                        {
                            Directory.CreateDirectory(sdCovDir);
                            File.Copy(outPng, Path.Combine(sdCovDir, Path.GetFileName(dir) + ".png"), true);
                            extra = " (+ synced to SD!)";
                        }
                    }
                    SafeUi(() => _n64StatusLbl.Text = "Saved 200x200 box art (" + usedName + ")" + extra + ":\r\n" + outPng);
                    N64Log("Saved 200x200 cover (" + usedName + ")" + extra, 100);
                }
                catch (Exception ex)
                {
                    SafeUi(() => _n64StatusLbl.Text = "Cover fetch: " + ex.Message);
                    N64Log("Cover fetch note: " + ex.Message, 100);
                }
            });
        }

        private Panel BuildAboutPage()
        {
            Panel p = new Panel { Dock = DockStyle.Fill };
            _cardAboutInfo = new NeoCard { Dock = DockStyle.Fill, HeaderText = "PROJECT ARCADIA MANAGER  |  ABOUT & PORTABILITY" };
            Panel statusBar = new Panel { Dock = DockStyle.Top, Height = 46, Padding = new Padding(4, 2, 4, 6), BackColor = Color.Transparent };
            _statusLocal = new Label { Dock = DockStyle.Top, Height = 20, Font = new Font("Segoe UI", 9.0f, FontStyle.Bold), Text = "MODE: PORTABLE (fetches from GitHub)" };
            _statusRemote = new Label { Dock = DockStyle.Top, Height = 18, Font = new Font("Segoe UI", 8.6f, FontStyle.Regular), Text = "Latest release: checking..." };
            statusBar.Controls.Add(_statusRemote);
            statusBar.Controls.Add(_statusLocal);

            _aboutBox = MakeInfoBox(
                "PROJECT ARCADIA  (Arcadia OS v2.1.5)\r\n" +
                "Open-source Switch-style OS for the R36S V2.7 clone (HiChip E3100, MIPS 74Kc, 128 MB RAM).\r\n\r\n" +
                "PORTABILITY:\r\n" +
                "- Single zero-dependency EXE for Windows 10 and Windows 11.\r\n" +
                "- Automatically fetches scripts, updates, native C ports, and extra cores from GitHub.\r\n\r\n" +
                "HOW GAMES RUN:\r\n" +
                "- Native C Ports (.arc/.elf): compiled directly for MIPS 74Kc Linux /dev/fb0 (zero emulator).\r\n" +
                "- Extra Retro Systems & PICO-8/TIC-80: lightweight C Libretro cores loaded from SD/USB.\r\n" +
                "- Java ME (J2ME): powered by nano_j2me (MIPS32 JIT / ARMv7+NEON / ARM64 JIT).\r\n\r\n" +
                "LINKS:\r\n" +
                "- Website:     https://mehuljain866.github.io/Project-Arcadia/\r\n" +
                "- Repository:  https://github.com/mehuljain866/Project-Arcadia\r\n" +
                "- Releases:    https://github.com/mehuljain866/Project-Arcadia/releases/latest\r\n\r\n" +
                "LICENSE & CREDIT:\r\n" +
                "Licensed under GNU GPLv3. Based on nzeuslab/nzeus-deck and SiarheiVolkau/linux-hichip."
            );
            _cardAboutInfo.Controls.Add(_aboutBox);
            _cardAboutInfo.Controls.Add(statusBar);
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
                Font = new Font("Consolas", 8.6f, FontStyle.Regular),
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
            _pageStore.Visible = (idx == 1);
            _pageSaves.Visible = (idx == 2);
            _pageScreen.Visible = (idx == 3);
            _pageTools.Visible = (idx == 4);
            _pageDeck.Visible = (idx == 5);
            _pageCinema.Visible = (idx == 6);
            _pageWeb.Visible = (idx == 7);
            _pageGuide.Visible = (idx == 8);
            _pageAbout.Visible = (idx == 9);
            if (_pageN64 != null) _pageN64.Visible = (idx == 10);
            StyleTabs();
        }

        private void StyleTabs()
        {
            Color[] activeCols = { _th.Yellow, _th.Lime, _th.Mint, _th.Sky, _th.Coral, _th.Yellow, _th.Coral, _th.Violet, _th.Yellow, _th.Lime, _th.Violet };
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

            NeoCard[] cards = { _cardOs, _cardGame, _cardTool, _cardLog, _cardSavesPlay, _cardSavesSlots, _cardScrCfg, _cardScrPrev, _cardVideoConv, _cardWpMaker, _cardDeckGrid, _cardDeckEdit, _cardCinGrab, _cardCinQueue, _cardWebCatch, _cardWebSaved, _cardGuideSteps, _cardGuideKeys, _cardGuideSystems, _cardAboutInfo, _cardN64Rom, _cardN64Opt };
            Color[] tabCols = { _th.Coral, _th.Mint, _th.Violet, _th.Yellow, _th.Mint, _th.Sky, _th.Sky, _th.Yellow, _th.Coral, _th.Sky, _th.Yellow, _th.Coral, _th.Coral, _th.Yellow, _th.Mint, _th.Yellow, _th.Yellow, _th.Coral, _th.Lime, _th.Sky, _th.Violet, _th.Mint };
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
            _accentBtns[0].FillColor = _th.Sky;    _accentBtns[0].InkColor = Color.FromArgb(17, 17, 17);
            _accentBtns[1].FillColor = _th.Mint;   _accentBtns[1].InkColor = Color.FromArgb(17, 17, 17);
            _accentBtns[2].FillColor = _th.Coral;  _accentBtns[2].InkColor = Color.FromArgb(17, 17, 17);
            _accentBtns[3].FillColor = _th.Yellow; _accentBtns[3].InkColor = Color.FromArgb(17, 17, 17);

            foreach (RichTextBox r in new[] { _logBox, _guideKeysBox, _guideStepsBox, _guideSysBox, _aboutBox })
            {
                r.BackColor = _th.LogBg;
                r.ForeColor = _th.Text;
            }
            if (_logProgPanel != null)
            {
                _logProgPanel.BackColor = _th.Card;
                _logProgLbl.ForeColor = _th.Text;
            }

            if (_devBar != null)
            {
                _devBar.BackColor = _th.Bg;
                _devTitleLbl.ForeColor = _th.Text;
                _devSpecLbl.ForeColor = _th.Muted;
                _devCombo.BackColor = _th.Card;
                _devCombo.ForeColor = _th.Text;
                if (_devCfgBtn != null)
                {
                    _devCfgBtn.FillColor = _th.Yellow;
                    _devCfgBtn.InkColor = Color.FromArgb(17, 17, 17);
                    _devCfgBtn.BorderColor = _th.Border;
                    _devCfgBtn.ShadowColor = _th.Shadow;
                    _devCfgBtn.Invalidate();
                }
            }
            if (_storeList != null)
            {
                _storeList.BackColor = _th.Bg;
                _storeStatusLbl.ForeColor = _th.Muted;
                StyleStoreFilters();
                RenderStoreList();
            }
            if (_vidPickBtn != null)
            {
                foreach (NeoButton tb in new[] { _vidPickBtn, _wpPickBtn, _wpSaveBtn })
                {
                    tb.FillColor = _th.NeutralBtn; tb.InkColor = _th.Text;
                    tb.BorderColor = _th.Border; tb.ShadowColor = _th.Shadow; tb.Invalidate();
                }
                _vidConvBtn.FillColor = _th.Coral; _vidConvBtn.InkColor = Color.FromArgb(17, 17, 17);
                _vidConvBtn.BorderColor = _th.Border; _vidConvBtn.ShadowColor = _th.Shadow; _vidConvBtn.Invalidate();
                _wpSendBtn.FillColor = _th.Mint; _wpSendBtn.InkColor = Color.FromArgb(17, 17, 17);
                _wpSendBtn.BorderColor = _th.Border; _wpSendBtn.ShadowColor = _th.Shadow; _wpSendBtn.Invalidate();
                foreach (Label lb in new[] { _vidFileLbl, _vidStatusLbl, _vidFfmpegLbl, _wpStatusLbl, _wpBlurLbl, _wpDimLbl })
                {
                    lb.ForeColor = _th.Text;
                    lb.BackColor = _th.Card;
                }
                _wpBlurBar.BackColor = _th.Card;
                _wpDimBar.BackColor = _th.Card;
                _vidSendChk.ForeColor = _th.Text;
                _vidSendChk.BackColor = _th.Card;
                _wpPic.BackColor = _th.LogBg;
            }
            if (_savesRefreshBtn != null)
            {
                _savesRefreshBtn.FillColor = _th.NeutralBtn; _savesRefreshBtn.InkColor = _th.Text;
                _savesPushBtn.FillColor = _th.Mint; _savesPushBtn.InkColor = Color.FromArgb(17, 17, 17);
                _savesBackupBtn.FillColor = _th.Yellow; _savesBackupBtn.InkColor = Color.FromArgb(17, 17, 17);
                _savesSetLastBtn.FillColor = _th.Sky; _savesSetLastBtn.InkColor = Color.FromArgb(17, 17, 17);
                _savesEditBtn.FillColor = _th.NeutralBtn; _savesEditBtn.InkColor = _th.Text;
                _savesResetBtn.FillColor = _th.Coral; _savesResetBtn.InkColor = Color.FromArgb(17, 17, 17);
                _savesImportBtn.FillColor = _th.Lime; _savesImportBtn.InkColor = Color.FromArgb(17, 17, 17);
                _savesExportBtn.FillColor = _th.NeutralBtn; _savesExportBtn.InkColor = _th.Text;
                _savesDelSlotBtn.FillColor = _th.Coral; _savesDelSlotBtn.InkColor = Color.FromArgb(17, 17, 17);
                foreach (NeoButton sb in new[] { _savesRefreshBtn, _savesPushBtn, _savesBackupBtn, _savesSetLastBtn, _savesEditBtn, _savesResetBtn, _savesImportBtn, _savesExportBtn, _savesDelSlotBtn })
                { sb.BorderColor = _th.Border; sb.ShadowColor = _th.Shadow; sb.Invalidate(); }
                _savesTimeList.BackColor = _th.LogBg; _savesTimeList.ForeColor = _th.Text;
                _savesSlotList.BackColor = _th.LogBg; _savesSlotList.ForeColor = _th.Text;
                _savesThumbPic.BackColor = _th.LogBg;
                _savesSummaryLbl.ForeColor = _th.Text; _savesTargetLbl.ForeColor = _th.Muted; _savesStatusLbl.ForeColor = _th.Text;
            }
            if (_scrStartBtn != null)
            {
                _scrStartBtn.FillColor = _scrRunning ? _th.Coral : _th.Mint; _scrStartBtn.InkColor = Color.FromArgb(17, 17, 17);
                _scrDetectBtn.FillColor = _th.Yellow; _scrDetectBtn.InkColor = Color.FromArgb(17, 17, 17);
                _scrCenterBtn.FillColor = _th.NeutralBtn; _scrCenterBtn.InkColor = _th.Text;
                if (_scrWinDispBtn != null) { _scrWinDispBtn.FillColor = _th.Sky; _scrWinDispBtn.InkColor = Color.FromArgb(17, 17, 17); _scrWinDispBtn.BorderColor = _th.Border; _scrWinDispBtn.ShadowColor = _th.Shadow; _scrWinDispBtn.Invalidate(); }
                if (_scrFullBtn != null) { _scrFullBtn.FillColor = _th.Yellow; _scrFullBtn.InkColor = Color.FromArgb(17, 17, 17); _scrFullBtn.BorderColor = _th.Border; _scrFullBtn.ShadowColor = _th.Shadow; _scrFullBtn.Invalidate(); }
                if (_scrModeBar != null) _scrModeBar.BackColor = _th.Bg;
                if (_scrModeMirrorBtn != null && _scrModeSecondBtn != null)
                {
                    _scrModeMirrorBtn.FillColor = _scrMirrorMode ? _th.Mint : _th.NeutralBtn;
                    _scrModeMirrorBtn.InkColor = _scrMirrorMode ? Color.FromArgb(17, 17, 17) : _th.Text;
                    _scrModeSecondBtn.FillColor = _scrMirrorMode ? _th.NeutralBtn : _th.Sky;
                    _scrModeSecondBtn.InkColor = _scrMirrorMode ? _th.Text : Color.FromArgb(17, 17, 17);
                    foreach (NeoButton mb in new[] { _scrModeMirrorBtn, _scrModeSecondBtn })
                    { mb.BorderColor = _th.Border; mb.ShadowColor = _th.Shadow; mb.Invalidate(); }
                }
                if (_mirPanel != null)
                {
                    _mirPanel.BackColor = _th.Card;
                    _mirInfoLbl.ForeColor = _th.Text; _mirInfoLbl.BackColor = _th.Card;
                    _mirIpLbl.ForeColor = _th.Text; _mirIpLbl.BackColor = _th.Card;
                    _mirStatusLbl.ForeColor = _th.Text; _mirStatusLbl.BackColor = _th.Card;
                    _mirIpBox.BackColor = _th.LogBg; _mirIpBox.ForeColor = _th.Text;
                    _mirAutoChk.ForeColor = _th.Text; _mirAutoChk.BackColor = _th.Card;
                    _mirDetectBtn.FillColor = _th.Yellow; _mirDetectBtn.InkColor = Color.FromArgb(17, 17, 17);
                    _mirStartBtn.FillColor = _mirRunning ? _th.Coral : _th.Mint; _mirStartBtn.InkColor = Color.FromArgb(17, 17, 17);
                    foreach (NeoButton mb in new[] { _mirDetectBtn, _mirStartBtn })
                    { mb.BorderColor = _th.Border; mb.ShadowColor = _th.Shadow; mb.Invalidate(); }
                }
                if (_scrAutoChk != null) { _scrAutoChk.ForeColor = _th.Text; _scrAutoChk.BackColor = _th.Card; }
                foreach (NeoButton sb in new[] { _scrStartBtn, _scrDetectBtn, _scrCenterBtn })
                { sb.BorderColor = _th.Border; sb.ShadowColor = _th.Shadow; sb.Invalidate(); }
                _scrIpBox.BackColor = _th.LogBg; _scrIpBox.ForeColor = _th.Text;
                _scrPrevPic.BackColor = _th.LogBg;
                _scrStatusLbl.ForeColor = _th.Text;
                foreach (Label sl in new[] { _scrInfoLbl, _scrIpLbl, _scrSrcLbl, _scrFpsLbl, _scrRegLbl })
                    sl.ForeColor = _th.Text;
                _scrInfoLbl.BackColor = _th.Card;
                foreach (Label sl in new[] { _scrIpLbl, _scrSrcLbl, _scrFpsLbl, _scrRegLbl }) sl.BackColor = _th.Card;
                _scrStatusLbl.BackColor = _th.Card;
            }
            if (_updBanner != null)
            {
                _updBanner.BackColor = _th.Bg;
                _updBannerLbl.ForeColor = _th.Text;
                _updBannerLbl.BackColor = _th.Bg;
                _btnCheckUpd.FillColor = _th.Yellow; _btnCheckUpd.InkColor = Color.FromArgb(17, 17, 17);
                _btnCheckUpd.BorderColor = _th.Border; _btnCheckUpd.ShadowColor = _th.Shadow; _btnCheckUpd.Invalidate();
                _btnUpdateApp.FillColor = _appUpdateAvail ? _th.Lime : _th.NeutralBtn;
                _btnUpdateApp.InkColor = _appUpdateAvail ? Color.FromArgb(17, 17, 17) : _th.Text;
                _btnUpdateApp.BorderColor = _th.Border; _btnUpdateApp.ShadowColor = _th.Shadow; _btnUpdateApp.Invalidate();
            }
            if (_deckApplyBtn != null)
            {
                _deckApplyBtn.FillColor = _th.Sky; _deckApplyBtn.InkColor = Color.FromArgb(17, 17, 17);
                _deckSaveBtn.FillColor = _th.Mint; _deckSaveBtn.InkColor = Color.FromArgb(17, 17, 17);
                _deckResetBtn.FillColor = _th.Coral; _deckResetBtn.InkColor = Color.FromArgb(17, 17, 17);
                foreach (NeoButton db in new[] { _deckApplyBtn, _deckSaveBtn, _deckResetBtn })
                { db.BorderColor = _th.Border; db.ShadowColor = _th.Shadow; db.Invalidate(); }
                if (_deckDialApplyBtn != null)
                {
                    _deckDialApplyBtn.FillColor = _th.Mint; _deckDialApplyBtn.InkColor = Color.FromArgb(17, 17, 17);
                    _deckDialApplyBtn.BorderColor = _th.Border; _deckDialApplyBtn.ShadowColor = _th.Shadow; _deckDialApplyBtn.Invalidate();
                }
                if (_deckInsertBtns != null)
                    foreach (NeoButton ib in _deckInsertBtns)
                    { ib.FillColor = _th.Yellow; ib.InkColor = Color.FromArgb(17, 17, 17); ib.BorderColor = _th.Border; ib.ShadowColor = _th.Shadow; ib.Invalidate(); }
                if (_deckPickAppBtn != null)
                {
                    _deckPickAppBtn.FillColor = _th.Lime; _deckPickAppBtn.InkColor = Color.FromArgb(17, 17, 17);
                    _deckBrowseExeBtn.FillColor = _th.Violet; _deckBrowseExeBtn.InkColor = Color.FromArgb(17, 17, 17);
                    _deckTestAppBtn.FillColor = _th.NeutralBtn; _deckTestAppBtn.InkColor = _th.Text;
                    foreach (NeoButton ab in new[] { _deckPickAppBtn, _deckBrowseExeBtn, _deckTestAppBtn })
                    { ab.BorderColor = _th.Border; ab.ShadowColor = _th.Shadow; ab.Invalidate(); }
                }
                foreach (TextBox tb in new[] { _deckLabelBox, _deckSubBox, _deckValBox }) { tb.BackColor = _th.LogBg; tb.ForeColor = _th.Text; }
                _deckKindBox.BackColor = _th.LogBg; _deckKindBox.ForeColor = _th.Text;
                if (_deckDialModeBox != null) { _deckDialModeBox.BackColor = _th.LogBg; _deckDialModeBox.ForeColor = _th.Text; }
                foreach (Label dl in new[] { _deckTargetLbl, _deckHelpLbl, _deckStatusLbl }) { dl.ForeColor = _th.Text; dl.BackColor = _th.Card; }
                if (_deckDialTitleLbl != null)
                {
                    _deckDialTitleLbl.ForeColor = _th.Text; _deckDialTitleLbl.BackColor = _th.Card;
                    _deckDialDescLbl.ForeColor = _th.Text; _deckDialDescLbl.BackColor = _th.Card;
                    _deckDialNoteLbl.ForeColor = _th.Text; _deckDialNoteLbl.BackColor = _th.LogBg;
                }
                if (_deckMacroPanel != null) _deckMacroPanel.BackColor = _th.Card;
                if (_deckDialPanel != null) _deckDialPanel.BackColor = _th.Card;
                RefreshDeckGridUI();
            }
            if (_n64PickBtn != null)
            {
                _n64PickBtn.FillColor = _th.Yellow; _n64PickBtn.InkColor = Color.FromArgb(17, 17, 17);
                _n64PrepareBtn.FillColor = _th.Mint; _n64PrepareBtn.InkColor = Color.FromArgb(17, 17, 17);
                _n64SyncBtn.FillColor = _th.Sky; _n64SyncBtn.InkColor = Color.FromArgb(17, 17, 17);
                _n64OpenDirBtn.FillColor = _th.NeutralBtn; _n64OpenDirBtn.InkColor = _th.Text;
                foreach (NeoButton nb in new[] { _n64PickBtn, _n64PrepareBtn, _n64SyncBtn, _n64OpenDirBtn })
                { nb.BorderColor = _th.Border; nb.ShadowColor = _th.Shadow; nb.Invalidate(); }
                foreach (Label nl in new[] { _n64DeviceLbl, _n64RomInfoLbl, _n64BudgetLbl, _n64StatusLbl, _n64MaxOptLbl })
                { nl.ForeColor = _th.Text; nl.BackColor = _th.Card; }
                if (_n64TermBox != null)
                {
                    _n64TermBox.BackColor = Color.FromArgb(14, 17, 22);
                    _n64TermBox.ForeColor = Color.FromArgb(134, 239, 172);
                }
                RefreshN64DeviceBanner();
            }
            if (_cinFetchBtn != null)
            {
                _cinFetchBtn.FillColor = _th.Yellow; _cinFetchBtn.InkColor = Color.FromArgb(17, 17, 17);
                _cinGrabBtn.FillColor = _th.Coral; _cinGrabBtn.InkColor = Color.FromArgb(17, 17, 17);
                _cinSyncBtn.FillColor = _th.Mint; _cinSyncBtn.InkColor = Color.FromArgb(17, 17, 17);
                _cinRefreshBtn.FillColor = _th.NeutralBtn; _cinRefreshBtn.InkColor = _th.Text;
                _cinDelBtn.FillColor = _th.Coral; _cinDelBtn.InkColor = Color.FromArgb(17, 17, 17);
                foreach (NeoButton cb in new[] { _cinFetchBtn, _cinGrabBtn, _cinSyncBtn, _cinRefreshBtn, _cinDelBtn })
                { cb.BorderColor = _th.Border; cb.ShadowColor = _th.Shadow; cb.Invalidate(); }
                foreach (TextBox tb in new[] { _cinUrlBox, _cinRefBox, _cinTitleBox, _cinEpTitleBox }) { tb.BackColor = _th.LogBg; tb.ForeColor = _th.Text; }
                _cinKindBox.BackColor = _th.LogBg; _cinKindBox.ForeColor = _th.Text;
                _cinQueueList.BackColor = _th.LogBg; _cinQueueList.ForeColor = _th.Text;
                _cinPosterPic.BackColor = _th.LogBg;
                foreach (Label cl in new[] { _cinToolLbl, _cinStatusLbl, _cinMetaLbl, _cinTargetLbl }) { cl.ForeColor = _th.Text; cl.BackColor = _th.Card; }
            }
            if (_webFetchBtn != null)
            {
                _webFetchBtn.FillColor = _th.Mint; _webFetchBtn.InkColor = Color.FromArgb(17, 17, 17);
                _webImportBtn.FillColor = _th.Yellow; _webImportBtn.InkColor = Color.FromArgb(17, 17, 17);
                _webRefreshBtn.FillColor = _th.NeutralBtn; _webRefreshBtn.InkColor = _th.Text;
                _webDelBtn.FillColor = _th.Coral; _webDelBtn.InkColor = Color.FromArgb(17, 17, 17);
                foreach (NeoButton wb in new[] { _webFetchBtn, _webImportBtn, _webRefreshBtn, _webDelBtn })
                { wb.BorderColor = _th.Border; wb.ShadowColor = _th.Shadow; wb.Invalidate(); }
                _webUrlBox.BackColor = _th.LogBg; _webUrlBox.ForeColor = _th.Text;
                _webListBox.BackColor = _th.LogBg; _webListBox.ForeColor = _th.Text;
                _webStatusLbl.ForeColor = _th.Text; _webTargetLbl.ForeColor = _th.Muted; _webFollowChk.ForeColor = _th.Text;
            }

            // Guarantee zero invisible labels/checkboxes in Dark OR Light mode across ALL NeoCards!
            foreach (NeoCard card in cards)
            {
                if (card == null) continue;
                ThemeCardChildren(card);
            }
            StyleTabs();
            CheckEnvironment();
            _headerPanel.Invalidate();
        }

        private void ThemeCardChildren(Control parent)
        {
            foreach (Control c in parent.Controls)
            {
                if (c is Label)
                {
                    c.BackColor = _th.Card;
                    // Preserve explicit warning/accent colors (red/green/amber)
                    Color fc = c.ForeColor;
                    bool isDarkNeutral = (fc.R < 90 && fc.G < 90 && fc.B < 90);
                    bool isLightNeutral = (fc.R > 190 && fc.G > 190 && fc.B > 190);
                    if (fc == SystemColors.ControlText || fc == Color.Black || fc == Color.White || isDarkNeutral || isLightNeutral)
                        c.ForeColor = _th.Text;
                }
                else if (c is CheckBox)
                {
                    c.BackColor = _th.Card;
                    c.ForeColor = _th.Text;
                }
                else if (c is TrackBar)
                {
                    c.BackColor = _th.Card;
                }
                else if (c is Panel && !(c is NeoCard) && !(c is DeckConsoleCanvas))
                {
                    ThemeCardChildren(c);
                }
            }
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
                _statusLocal.Text = "MODE: PORTABLE (fetches from GitHub)";
                _statusLocal.ForeColor = _th.Text;
            }
            if (string.IsNullOrEmpty(_statusRemote.Text))
                _statusRemote.Text = "Latest release: checking...";
            _statusRemote.ForeColor = _th.Muted;
        }

        private static string GetCurrentAppVersionString()
        {
            try
            {
                var v = System.Reflection.Assembly.GetExecutingAssembly().GetName().Version;
                return v != null ? v.ToString() : "2.1.5.0";
            }
            catch { return "2.1.5.0"; }
        }

        private static string HttpGetTextWithCurlFallback(string url, int timeoutSec)
        {
            try
            {
                HttpWebRequest req = (HttpWebRequest)WebRequest.Create(url);
                req.UserAgent = "Project-Arcadia-Manager";
                req.Timeout = timeoutSec * 1000;
                req.ReadWriteTimeout = timeoutSec * 1000;
                using (HttpWebResponse resp = (HttpWebResponse)req.GetResponse())
                using (StreamReader sr = new StreamReader(resp.GetResponseStream(), System.Text.Encoding.UTF8))
                    return sr.ReadToEnd();
            }
            catch
            {
                try
                {
                    var psi = new ProcessStartInfo("curl.exe", "-4 -sSL --retry 2 --connect-timeout " + timeoutSec + " --max-time " + (timeoutSec + 6) + " -H \"User-Agent: Project-Arcadia-Manager\" \"" + url + "\"")
                    {
                        CreateNoWindow = true, UseShellExecute = false, RedirectStandardOutput = true, RedirectStandardError = true
                    };
                    using (var proc = Process.Start(psi))
                    {
                        string outTxt = proc.StandardOutput.ReadToEnd();
                        proc.WaitForExit((timeoutSec + 8) * 1000);
                        if (proc.ExitCode == 0 && !string.IsNullOrWhiteSpace(outTxt)) return outTxt;
                    }
                }
                catch { }
            }
            return null;
        }

        private static string ExtractJsonString(string json, string key)
        {
            if (string.IsNullOrEmpty(json)) return "";
            Match m = Regex.Match(json, "\"" + Regex.Escape(key) + "\"\\s*:\\s*\"([^\"]*)\"");
            return m.Success ? m.Groups[1].Value : "";
        }

        private static long ExtractJsonLong(string json, string key)
        {
            if (string.IsNullOrEmpty(json)) return 0;
            Match m = Regex.Match(json, "\"" + Regex.Escape(key) + "\"\\s*:\\s*(\\d+)");
            long v;
            return (m.Success && long.TryParse(m.Groups[1].Value, out v)) ? v : 0;
        }

        private static Version ParseVersionSafe(string s)
        {
            if (string.IsNullOrWhiteSpace(s)) return new Version(0, 0, 0, 0);
            string clean = s.Trim().TrimStart('v', 'V');
            int sp = clean.IndexOfAny(new[] { ' ', '-', '+' });
            if (sp > 0) clean = clean.Substring(0, sp);
            string[] parts = clean.Split('.');
            int maj = 0, min = 0, bld = 0, rev = 0;
            if (parts.Length > 0) int.TryParse(parts[0], out maj);
            if (parts.Length > 1) int.TryParse(parts[1], out min);
            if (parts.Length > 2) int.TryParse(parts[2], out bld);
            if (parts.Length > 3) int.TryParse(parts[3], out rev);
            return new Version(Math.Max(0, maj), Math.Max(0, min), Math.Max(0, bld), Math.Max(0, rev));
        }

        /* Compare up to the 3rd component (Major.Minor.Patch); 4th decimal is ignored for update prompts. */
        private static int CompareVersion3(Version a, Version b)
        {
            if (a.Major != b.Major) return a.Major.CompareTo(b.Major);
            if (a.Minor != b.Minor) return a.Minor.CompareTo(b.Minor);
            return a.Build.CompareTo(b.Build);
        }

        private static string FindLocalCardVersion(out string localSha, out string cardDesc)
        {
            localSha = ""; cardDesc = "";
            foreach (DriveInfo di in DriveInfo.GetDrives())
            {
                try
                {
                    if (!di.IsReady) continue;
                    string nz = Path.Combine(di.RootDirectory.FullName, "nzeus");
                    if (!Directory.Exists(nz)) continue;
                    string ver = "";
                    string vp = Path.Combine(nz, "VERSION");
                    if (File.Exists(vp)) ver = File.ReadAllText(vp).Trim();
                    string sp = Path.Combine(nz, "nzroot.img.sha256");
                    if (File.Exists(sp))
                    {
                        string line = File.ReadAllText(sp).Trim();
                        if (line.Length >= 64) localSha = line.Substring(0, 64).ToLowerInvariant();
                    }
                    cardDesc = di.Name;
                    return ver;
                }
                catch { }
            }
            return null;
        }

        private void FetchLatestReleaseAsync()
        {
            CheckUpdatesAsync(false);
        }

        private void SafeUi(Action act)
        {
            if (IsDisposed || Disposing) return;
            if (InvokeRequired)
            {
                if (IsHandleCreated) BeginInvoke(act);
                return;
            }
            act();
        }

        private void CheckUpdatesAsync(bool interactive)
        {
            if (_btnCheckUpd != null)
            {
                SafeUi(() =>
                {
                    _btnCheckUpd.Enabled = false;
                    _btnCheckUpd.Text = "CHECKING...";
                    if (interactive && _updBannerLbl != null) _updBannerLbl.Text = "Checking GitHub for App & OS firmware updates (no SD card required)...";
                });
            }
            Task.Run(() =>
            {
                string curAppStr = GetCurrentAppVersionString();
                Version curAppVer = ParseVersionSafe(curAppStr);

                // 1. Primary source: more/version.json (fast raw.githubusercontent.com, zero API rate limit)
                string vjson = HttpGetTextWithCurlFallback(RawVersionJsonUrl + "?t=" + DateTime.UtcNow.Ticks, 8);
                string appVer = "", appUrl = AppDownloadFallbackUrl, appSha = "";
                string osTag = "", osVer = "", osSha = "", notes = "";
                long osGzBytes = 0;

                if (!string.IsNullOrEmpty(vjson) && vjson.Contains("app_version"))
                {
                    appVer = ExtractJsonString(vjson, "app_version");
                    string u = ExtractJsonString(vjson, "app_url");
                    if (!string.IsNullOrEmpty(u)) appUrl = u;
                    appSha = ExtractJsonString(vjson, "app_sha256").ToLowerInvariant();
                    osTag = ExtractJsonString(vjson, "os_tag");
                    osVer = ExtractJsonString(vjson, "os_version");
                    osSha = ExtractJsonString(vjson, "os_sha256").ToLowerInvariant();
                    osGzBytes = ExtractJsonLong(vjson, "os_size_gz");
                    notes = ExtractJsonString(vjson, "notes");
                }

                // 2. Fallback / supplement: GitHub Releases API (so even without version.json it detects releases!)
                string rjson = HttpGetTextWithCurlFallback(ApiReleaseUrl, 8);
                bool hasImg = !string.IsNullOrEmpty(osSha);
                if (!string.IsNullOrEmpty(rjson) && rjson.Contains("\"tag_name\""))
                {
                    string tag = ExtractJsonString(rjson, "tag_name");
                    if (string.IsNullOrEmpty(osTag)) osTag = tag;
                    if (string.IsNullOrEmpty(osVer)) osVer = tag.TrimStart('v', 'V');
                    if (rjson.Contains("nzroot.img")) hasImg = true;
                }

                // 3. Fallback OS SHA from matching release tag checksum file if missing
                if (string.IsNullOrEmpty(osSha) && hasImg)
                {
                    string shaUrl = !string.IsNullOrEmpty(osTag)
                        ? (RepoUrl + "/releases/download/" + osTag + "/nzroot.img.sha256")
                        : (RepoUrl + "/releases/latest/download/nzroot.img.sha256");
                    string shTxt = HttpGetTextWithCurlFallback(shaUrl, 8);
                    if (!string.IsNullOrEmpty(shTxt) && shTxt.Trim().Length >= 64)
                        osSha = shTxt.Trim().Substring(0, 64).ToLowerInvariant();
                }

                bool reached = !string.IsNullOrEmpty(appVer) || !string.IsNullOrEmpty(osTag);
                bool appNewer = reached && !string.IsNullOrEmpty(appVer) && CompareVersion3(ParseVersionSafe(appVer), curAppVer) > 0;

                // Optional check if an SD card happens to be plugged in (instant marker check; never required!)
                string cardSha, cardDesc;
                string cardVer = FindLocalCardVersion(out cardSha, out cardDesc);
                bool osDiffOnCard = false;
                string osSummary;
                if (!reached)
                {
                    osSummary = "OS: offline";
                }
                else if (cardVer != null)
                {
                    if (!string.IsNullOrEmpty(cardVer) && !string.IsNullOrEmpty(osVer))
                        osDiffOnCard = CompareVersion3(ParseVersionSafe(osVer), ParseVersionSafe(cardVer)) > 0;
                    if (!osDiffOnCard && !string.IsNullOrEmpty(cardSha) && !string.IsNullOrEmpty(osSha) && string.IsNullOrEmpty(cardVer))
                        osDiffOnCard = !cardSha.Equals(osSha, StringComparison.OrdinalIgnoreCase);
                    osSummary = "SD " + cardDesc + ": " + (osDiffOnCard ? ("OS UPDATE READY (" + osTag + ")") : ("OS up to date (" + (string.IsNullOrEmpty(cardVer) ? osTag : cardVer) + ")"));
                }
                else
                {
                    string shortSha = osSha.Length >= 8 ? (" #" + osSha.Substring(0, 8)) : "";
                    string szMb = osGzBytes > 0 ? (" · " + (osGzBytes / 1048576) + " MB") : "";
                    osSummary = "OS online: " + (string.IsNullOrEmpty(osTag) ? "v?" : osTag) + (string.IsNullOrEmpty(osVer) ? "" : (" (v" + osVer + ")")) + shortSha + szMb + " [no SD plugged in]";
                }

                SafeUi(() =>
                {
                    _latestAppVer = appVer;
                    _latestAppUrl = appUrl;
                    _latestAppSha = appSha;
                    _latestOsTag = osTag;
                    _latestOsVer = osVer;
                    _latestOsSha = osSha;
                    _latestOsGzBytes = osGzBytes;
                    _appUpdateAvail = appNewer;

                    if (_btnCheckUpd != null)
                    {
                        _btnCheckUpd.Enabled = true;
                        _btnCheckUpd.Text = "CHECK UPDATES";
                    }
                    if (_btnUpdateApp != null)
                    {
                        _btnUpdateApp.Text = appNewer ? ("UPDATE -> v" + appVer) : "UPDATE APP";
                        _btnUpdateApp.FillColor = appNewer ? _th.Lime : _th.NeutralBtn;
                        _btnUpdateApp.InkColor = appNewer ? Color.FromArgb(17, 17, 17) : _th.Text;
                        _btnUpdateApp.Invalidate();
                    }

                    if (!reached)
                    {
                        _statusRemote.Text = "Release: offline / unreachable";
                        if (_updBannerLbl != null) _updBannerLbl.Text = "Offline — could not reach GitHub. Check internet and retry.";
                        Log("[Updates] Could not reach GitHub.");
                        if (interactive) MessageBox.Show("Could not reach GitHub to check for updates.\nCheck your internet connection and try again.", "Update Check", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                        return;
                    }

                    string appSummary = appNewer
                        ? ("APP UPDATE: v" + curAppStr + " -> v" + appVer)
                        : ("App v" + curAppStr + " (up to date)");
                    _statusRemote.Text = "Release: " + (string.IsNullOrEmpty(osTag) ? "ready" : osTag) + (appNewer ? ("  [APP v" + appVer + "!]") : (hasImg ? "  [OS ready]" : ""));
                    if (_updBannerLbl != null) _updBannerLbl.Text = appSummary + "   |   " + osSummary;
                    Log("[Updates] " + appSummary + " | " + osSummary);
                    if (!string.IsNullOrEmpty(notes)) Log("[Updates] Notes: " + notes);

                    if (interactive)
                    {
                        string msg =
                            "COMPANION APP (Project Arcadia Manager)\n" +
                            "  Installed: v" + curAppStr + "\n" +
                            "  Latest:    " + (string.IsNullOrEmpty(appVer) ? "(not listed)" : "v" + appVer) + "\n" +
                            "  Status:    " + (appNewer ? "UPDATE AVAILABLE! Click [UPDATE APP] to install." : "Up to date!") + "\n\n" +
                            "ARCADIA OS FIRMWARE (nzroot.img)\n" +
                            "  Latest online: " + (string.IsNullOrEmpty(osTag) ? "?" : osTag) + (string.IsNullOrEmpty(osVer) ? "" : " (build " + osVer + ")") + "\n" +
                            (string.IsNullOrEmpty(osSha) ? "" : "  Build SHA256:  " + osSha.Substring(0, Math.Min(16, osSha.Length)) + "...\n") +
                            (cardVer != null
                                ? "  Plugged SD (" + cardDesc + "): " + (osDiffOnCard ? "UPDATE AVAILABLE — click [Update OS (Keep Data)]" : "Up to date!")
                                : "  Plugged SD: None detected (check works without SD card!)\n              Plug in your SD card to run [Update OS (Keep Data)].") +
                            (string.IsNullOrEmpty(notes) ? "" : "\n\nLATEST NOTES:\n" + notes);
                        MessageBox.Show(msg, "Project Arcadia Update Check", MessageBoxButtons.OK, MessageBoxIcon.Information);
                    }
                });
            });
        }

        private static string ComputeSha256Hex(string filePath)
        {
            using (var sha = System.Security.Cryptography.SHA256.Create())
            using (var fs = File.OpenRead(filePath))
            {
                byte[] hash = sha.ComputeHash(fs);
                return BitConverter.ToString(hash).Replace("-", "").ToLowerInvariant();
            }
        }

        private void SelfUpdateAppAsync()
        {
            string curExe = Application.ExecutablePath;
            string curStr = GetCurrentAppVersionString();
            string targetUrl = string.IsNullOrEmpty(_latestAppUrl) ? AppDownloadFallbackUrl : _latestAppUrl;
            string expectSha = _latestAppSha;

            if (!string.IsNullOrEmpty(_latestAppVer) && !_appUpdateAvail)
            {
                var dr = MessageBox.Show(
                    "You are already on v" + curStr + " (latest: v" + _latestAppVer + ").\n\nRe-download and replace Project Arcadia Manager.exe anyway?",
                    "App Already Up to Date", MessageBoxButtons.YesNo, MessageBoxIcon.Question);
                if (dr != DialogResult.Yes) return;
            }
            else if (_appUpdateAvail)
            {
                var dr = MessageBox.Show(
                    "Download and install Project Arcadia Manager v" + _latestAppVer + "?\n\nThe app will close briefly, replace itself in place, and restart automatically.",
                    "Update Companion App", MessageBoxButtons.YesNo, MessageBoxIcon.Question);
                if (dr != DialogResult.Yes) return;
            }

            if (_btnUpdateApp != null) { _btnUpdateApp.Enabled = false; _btnUpdateApp.Text = "UPDATING..."; }
            if (_updBannerLbl != null) _updBannerLbl.Text = "Downloading latest Project Arcadia Manager.exe...";
            Log("[SelfUpdate] Downloading " + targetUrl);

            Task.Run(() =>
            {
                string tmpNew = Path.Combine(Path.GetTempPath(), "Project.Arcadia.Manager.new.exe");
                try
                {
                    if (File.Exists(tmpNew)) File.Delete(tmpNew);
                    bool got = false;
                    try
                    {
                        using (WebClient wc = new WebClient())
                        {
                            wc.Headers.Add("User-Agent", "Project-Arcadia-Manager");
                            wc.DownloadFile(targetUrl, tmpNew);
                            got = File.Exists(tmpNew) && new FileInfo(tmpNew).Length > 50000;
                        }
                    }
                    catch { }

                    if (!got)
                    {
                        var psi = new ProcessStartInfo("curl.exe", "-4 -sSL --retry 3 --connect-timeout 20 --max-time 120 -o \"" + tmpNew + "\" \"" + targetUrl + "\"")
                        {
                            CreateNoWindow = true, UseShellExecute = false
                        };
                        using (var p = Process.Start(psi))
                        {
                            p.WaitForExit(130000);
                            got = (p.ExitCode == 0 && File.Exists(tmpNew) && new FileInfo(tmpNew).Length > 50000);
                        }
                    }
                    if (!got) throw new Exception("Download failed or file too small.");

                    // Validate Windows PE header (MZ)
                    byte[] hdr = new byte[2];
                    using (var fs = File.OpenRead(tmpNew)) { fs.Read(hdr, 0, 2); }
                    if (hdr[0] != 0x4D || hdr[1] != 0x5A) throw new Exception("Downloaded file is not a valid Windows EXE.");

                    // Verify SHA-256 when provided by version.json
                    string actualSha = ComputeSha256Hex(tmpNew);
                    if (!string.IsNullOrEmpty(expectSha) && !actualSha.Equals(expectSha, StringComparison.OrdinalIgnoreCase))
                        throw new Exception("SHA-256 mismatch (got " + actualSha.Substring(0, 12) + ", expected " + expectSha.Substring(0, 12) + ").");

                    // Spawn detached swap script: wait for current PID -> replace EXE -> relaunch -> delete self
                    int pid = Process.GetCurrentProcess().Id;
                    string batPath = Path.Combine(Path.GetTempPath(), "arcadia_self_update.cmd");
                    string bat =
                        "@echo off\r\n" +
                        "setlocal\r\n" +
                        ":waitloop\r\n" +
                        "tasklist /FI \"PID eq " + pid + "\" 2>NUL | find /I \"" + pid + "\" >NUL\r\n" +
                        "if not errorlevel 1 (\r\n" +
                        "  timeout /t 1 /nobreak >NUL\r\n" +
                        "  goto waitloop\r\n" +
                        ")\r\n" +
                        "move /Y \"" + tmpNew + "\" \"" + curExe + "\" >NUL\r\n" +
                        "if errorlevel 1 copy /Y \"" + tmpNew + "\" \"" + curExe + "\" >NUL\r\n" +
                        "del /Q \"" + tmpNew + "\" >NUL 2>&1\r\n" +
                        "start \"\" \"" + curExe + "\"\r\n" +
                        "del /Q \"%~f0\" >NUL 2>&1\r\n";
                    File.WriteAllText(batPath, bat, new System.Text.UTF8Encoding(false));

                    Log("[SelfUpdate] Verified (" + actualSha.Substring(0, 12) + "...). Restarting into new version...");
                    Process.Start(new ProcessStartInfo("cmd.exe", "/c \"" + batPath + "\"")
                    {
                        CreateNoWindow = true, UseShellExecute = false, WindowStyle = ProcessWindowStyle.Hidden
                    });
                    SafeUi(() => Application.Exit());
                }
                catch (Exception ex)
                {
                    SafeUi(() =>
                    {
                        if (_btnUpdateApp != null) { _btnUpdateApp.Enabled = true; _btnUpdateApp.Text = _appUpdateAvail ? ("UPDATE -> v" + _latestAppVer) : "UPDATE APP"; }
                        if (_updBannerLbl != null) _updBannerLbl.Text = "App update failed: " + ex.Message;
                        Log("[SelfUpdate] Error: " + ex.Message);
                        MessageBox.Show("Failed to update Project Arcadia Manager:\n" + ex.Message, "Update Failed", MessageBoxButtons.OK, MessageBoxIcon.Error);
                    });
                }
            });
        }

        private void DownloadScriptWithFallback(string url, string destPath)
        {
            string tmp = destPath + ".part";
            try
            {
                using (WebClient wc = new WebClient())
                {
                    wc.Headers.Add("User-Agent", "Project-Arcadia-Manager");
                    wc.DownloadFile(url, tmp);
                }
                if (File.Exists(tmp) && new FileInfo(tmp).Length > 0)
                {
                    if (File.Exists(destPath)) File.Delete(destPath);
                    File.Move(tmp, destPath);
                    return;
                }
            }
            catch { }

            try
            {
                var psi = new ProcessStartInfo("curl.exe", "-4 -fsSL --retry 3 --connect-timeout 15 --max-time 45 -H \"User-Agent: Project-Arcadia-Manager\" -o \"" + tmp + "\" \"" + url + "\"")
                {
                    CreateNoWindow = true, UseShellExecute = false
                };
                using (var p = Process.Start(psi))
                {
                    p.WaitForExit(50000);
                    if (p.ExitCode == 0 && File.Exists(tmp) && new FileInfo(tmp).Length > 0)
                    {
                        if (File.Exists(destPath)) File.Delete(destPath);
                        File.Move(tmp, destPath);
                        return;
                    }
                }
            }
            catch { }
            try { if (File.Exists(tmp)) File.Delete(tmp); } catch { }
            if (!File.Exists(destPath))
                throw new Exception("Could not download " + Path.GetFileName(destPath) + " from GitHub (check internet or keep more\\installer\\ beside the EXE).");
        }

        private string ResolveScriptDir(string scriptName)
        {
            bool needsCovers = (scriptName == "close-card.ps1" || scriptName == "sync-covers-usb.ps1");
            string[] candidates = new[]
            {
                Path.Combine(_exeDir, "more", "installer"),
                Path.Combine(_exeDir, "installer"),
                Path.GetFullPath(Path.Combine(_exeDir, "..", "more", "installer"))
            };
            foreach (string c in candidates)
            {
                if (File.Exists(Path.Combine(c, scriptName)) &&
                    File.Exists(Path.Combine(c, "ArcadiaCard.psm1")) &&
                    (!needsCovers || File.Exists(Path.Combine(c, "fetch-covers.ps1"))))
                    return c;
            }

            string tempDir = Path.Combine(Path.GetTempPath(), "arcadia-manager-scripts");
            Directory.CreateDirectory(tempDir);
            string psmPath = Path.Combine(tempDir, "ArcadiaCard.psm1");
            string scrPath = Path.Combine(tempDir, scriptName);
            Log("Fetching ArcadiaCard.psm1 (local more\\installer\\ not found)...");
            DownloadScriptWithFallback(RawInstallerBase + "ArcadiaCard.psm1", psmPath);
            Log("Fetching " + scriptName + "...");
            DownloadScriptWithFallback(RawInstallerBase + scriptName, scrPath);
            if (needsCovers)
            {
                Log("Fetching fetch-covers.ps1...");
                DownloadScriptWithFallback(RawInstallerBase + "fetch-covers.ps1", Path.Combine(tempDir, "fetch-covers.ps1"));
            }
            if (scriptName == "new-card.ps1" || scriptName == "fix-card.ps1")
            {
                try { DownloadScriptWithFallback(RawInstallerBase + "rescue-board.scr", Path.Combine(tempDir, "rescue-board.scr")); } catch { }
            }
            return tempDir;
        }

        private void RunTfgptCardAsync(string mode)
        {
            Task.Run(() =>
            {
                try
                {
                    string dir = Path.Combine(_exeDir, "ports", "r36s-a33");
                    if (!File.Exists(Path.Combine(dir, "tfgpt-card.bat")) || !File.Exists(Path.Combine(dir, "TfgptCard.psm1")))
                    {
                        dir = Path.Combine(Path.GetTempPath(), "arcadia-a33-tfgpt");
                        Directory.CreateDirectory(dir);
                        Log("Fetching TfgptCard.psm1...");
                        DownloadScriptWithFallback(RawRepoBase + "ports/r36s-a33/TfgptCard.psm1", Path.Combine(dir, "TfgptCard.psm1"));
                        Log("Fetching tfgpt-card.bat...");
                        DownloadScriptWithFallback(RawRepoBase + "ports/r36s-a33/tfgpt-card.bat", Path.Combine(dir, "tfgpt-card.bat"));
                    }
                    string bat = Path.Combine(dir, "tfgpt-card.bat");
                    Log("Launching TFGPT001 " + mode.ToUpperInvariant() + " (Admin prompt)...");
                    var psi = new ProcessStartInfo
                    {
                        FileName = "cmd.exe",
                        Arguments = "/c \"\"" + bat + "\" " + mode + "\"",
                        WorkingDirectory = dir,
                        UseShellExecute = true
                    };
                    Process.Start(psi);
                    Log("Opened TFGPT001 card tool (" + mode + ").");
                }
                catch (Exception ex)
                {
                    Log("TFGPT001 error: " + ex.Message);
                    SafeUi(() => MessageBox.Show("Could not launch TFGPT001 card tool:\n\n" + ex.Message, "TFGPT001 Error", MessageBoxButtons.OK, MessageBoxIcon.Error));
                }
            });
        }

        private void RunScriptAsync(string scriptName, bool elevate, bool interactiveWindow)
        {
            // Safety guard: NEVER run HiChip destructive or boot-sector scripts on RK3326 or Allwinner A33!
            if (!ActiveDevice().IsImageOs)
            {
                string msg = "Blocked for safety: '" + scriptName + "' is specific to the HiChip E3100 card layout.\r\n\r\n" +
                             "Active target: " + ActiveDevice().Name + " (" + ActiveDevice().InstallationType + ").\r\n" +
                             "Switch TARGET DEVICE to HiChip E3100 to use this tool, or click [Install Arcadia Port] for the safe overlay.";
                Log("[SAFETY] " + msg.Replace("\r\n", " "));
                MessageBox.Show(msg, "Blocked — Wrong Target Device", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            bool isInlineCardOp = (scriptName == "open-card.ps1" || scriptName == "close-card.ps1");
            if (isInlineCardOp && elevate && !IsRunningAsAdmin())
            {
                var ans = MessageBox.Show(
                    "'" + scriptName + "' needs Administrator privileges to access the R36S SD card.\r\n\r\n" +
                    "Restart Project Arcadia Manager as Administrator so it runs right inside this app (with live Activity Log & progress bar)?",
                    "Administrator Privileges Required",
                    MessageBoxButtons.YesNo,
                    MessageBoxIcon.Question);
                if (ans != DialogResult.Yes)
                {
                    Log("Cancelled — Administrator privileges declined for " + scriptName + ".");
                    return;
                }
                try
                {
                    Process.Start(new ProcessStartInfo
                    {
                        FileName = Application.ExecutablePath,
                        Arguments = "--run-action=" + scriptName,
                        WorkingDirectory = _exeDir,
                        UseShellExecute = true,
                        Verb = "runas"
                    });
                    Close();
                }
                catch (System.ComponentModel.Win32Exception)
                {
                    Log("Cancelled or administrator prompt declined.");
                }
                return;
            }

            bool streamInline = (!elevate && scriptName == "sync-covers-usb.ps1") || (isInlineCardOp && IsRunningAsAdmin());
            if (streamInline)
            {
                if (_logScriptRunning)
                {
                    Log("Another card/cover task is already running — wait for the progress bar to finish.");
                    return;
                }
                _logScriptRunning = true;
                string startLabel = scriptName == "open-card.ps1" ? "Opening R36S SD card..."
                    : scriptName == "close-card.ps1" ? "Checking card & cover art..."
                    : "Preparing cover sync...";
                SetLogProgress(0, 100, startLabel, true);
            }
            Task.Run(() =>
            {
                try
                {
                    string scriptDir = ResolveScriptDir(scriptName);
                    string scriptPath = Path.Combine(scriptDir, scriptName);
                    Log("Running " + scriptName + (streamInline ? " inline..." : (elevate ? " (Admin prompt)..." : "...")));

                    if (streamInline)
                    {
                        bool sawDone = false;
                        int total = 0;
                        string extraArgs = isInlineCardOp ? " -NoPause" : "";
                        ProcessStartInfo spsi = new ProcessStartInfo
                        {
                            FileName = "powershell.exe",
                            Arguments = "-NoLogo -NoProfile -ExecutionPolicy Bypass -File \"" + scriptPath + "\"" + extraArgs,
                            WorkingDirectory = _exeDir,
                            UseShellExecute = false,
                            RedirectStandardOutput = true,
                            RedirectStandardError = true,
                            CreateNoWindow = true
                        };
                        using (Process proc = new Process())
                        {
                            proc.StartInfo = spsi;
                            proc.OutputDataReceived += (s, ea) =>
                            {
                                string line = ea.Data;
                                if (string.IsNullOrWhiteSpace(line)) return;
                                Log(line.TrimEnd());
                                if (line.IndexOf("Closing R36S card:", StringComparison.OrdinalIgnoreCase) >= 0)
                                {
                                    SetLogProgress(0, 100, "Flushing & locking SD card...", true);
                                    return;
                                }
                                if (line.IndexOf("Opening R36S card:", StringComparison.OrdinalIgnoreCase) >= 0)
                                {
                                    SetLogProgress(0, 100, "Unlocking R36S SD card...", true);
                                    return;
                                }
                                if (line.IndexOf("Indexing ", StringComparison.OrdinalIgnoreCase) >= 0)
                                {
                                    SetLogProgress(0, 100, line.Replace("[Arcadia Covers] ", "").Trim(), true);
                                    return;
                                }
                                Match mOpen = Regex.Match(line, @"Card is now open at\s+([A-Z]:\\)", RegexOptions.IgnoreCase);
                                if (mOpen.Success)
                                {
                                    sawDone = true;
                                    SetLogProgress(100, 100, "Open at " + mOpen.Groups[1].Value);
                                    return;
                                }
                                if (line.StartsWith("Done! R36S boot-sector", StringComparison.OrdinalIgnoreCase))
                                {
                                    sawDone = true;
                                    SetLogProgress(100, 100, "Done — safe to eject SD card");
                                    return;
                                }
                                Match mFound = Regex.Match(line, @"Found\s+(\d+)\s+missing cover", RegexOptions.IgnoreCase);
                                if (mFound.Success)
                                {
                                    int n;
                                    if (int.TryParse(mFound.Groups[1].Value, out n))
                                    {
                                        total = n;
                                        if (n == 0) SetLogProgress(1, 1, "All covers already cached");
                                        else SetLogProgress(0, n, "0 / " + n + " (0%)");
                                    }
                                    return;
                                }
                                Match mStep = Regex.Match(line, @"\[(?:OK|--)\s+(\d+)/(\d+)\]");
                                if (mStep.Success)
                                {
                                    int d, t;
                                    if (int.TryParse(mStep.Groups[1].Value, out d) && int.TryParse(mStep.Groups[2].Value, out t) && t > 0)
                                    {
                                        total = t;
                                        int pct = (d * 100) / t;
                                        SetLogProgress(d, t, d + " / " + t + " (" + pct + "%)");
                                    }
                                    return;
                                }
                                Match mDone = Regex.Match(line, @"\[Arcadia Covers\]\s*Done:\s*(.+)", RegexOptions.IgnoreCase);
                                if (mDone.Success)
                                {
                                    sawDone = true;
                                    SetLogProgress(100, 100, "Done — " + mDone.Groups[1].Value.Trim());
                                }
                            };
                            proc.ErrorDataReceived += (s, ea) =>
                            {
                                if (!string.IsNullOrWhiteSpace(ea.Data)) Log("[ERR] " + ea.Data.TrimEnd());
                            };
                            proc.Start();
                            proc.BeginOutputReadLine();
                            proc.BeginErrorReadLine();
                            proc.WaitForExit();
                            if (!sawDone)
                            {
                                if (proc.ExitCode == 0)
                                    SetLogProgress(Math.Max(1, total), Math.Max(1, total), "Done");
                                else
                                    SetLogProgress(0, 1, "Stopped (exit " + proc.ExitCode + ")");
                            }
                        }
                        return;
                    }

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
                    if (streamInline) SetLogProgress(0, 1, "Cancelled");
                    Log("Cancelled or administrator permission declined.");
                }
                catch (Exception ex)
                {
                    if (streamInline) SetLogProgress(0, 1, "Error: " + ex.Message);
                    Log("Error: " + ex.Message);
                    SafeUi(() => MessageBox.Show("Could not launch " + scriptName + ":\n\n" + ex.Message, "Script Launch Error", MessageBoxButtons.OK, MessageBoxIcon.Error));
                }
                finally
                {
                    if (streamInline) _logScriptRunning = false;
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

        private void SetLogProgress(int value, int max, string status, bool marquee = false)
        {
            SafeUi(() =>
            {
                if (_logProgPanel == null) return;
                if (!_logProgPanel.Visible) _logProgPanel.Visible = true;
                if (marquee)
                {
                    _logProgBar.Style = ProgressBarStyle.Marquee;
                    _logProgBar.MarqueeAnimationSpeed = 30;
                }
                else
                {
                    _logProgBar.Style = ProgressBarStyle.Continuous;
                    int safeMax = Math.Max(1, max);
                    _logProgBar.Maximum = safeMax;
                    _logProgBar.Value = Math.Max(0, Math.Min(safeMax, value));
                }
                if (status != null) _logProgLbl.Text = status;
            });
        }

        private void Log(string line)
        {
            if (InvokeRequired) { Invoke((Action)(() => Log(line))); return; }
            _logBox.AppendText("[" + DateTime.Now.ToString("HH:mm:ss") + "] " + line + Environment.NewLine);
            _logBox.ScrollToCaret();
        }
    }

    class SharpCanvas : Control
    {
        public Image Image;
        public object SyncLock;
        public BorderStyle BorderStyle = BorderStyle.None;

        public SharpCanvas()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.Opaque, true);
            UpdateStyles();
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            var g = e.Graphics;
            g.Clear(BackColor);
            g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.Half;
            g.CompositingQuality = System.Drawing.Drawing2D.CompositingQuality.HighSpeed;

            Image img = Image;
            if (img != null)
            {
                object lk = SyncLock;
                if (lk != null)
                {
                    lock (lk) { DrawFit(g, img); }
                }
                else
                {
                    DrawFit(g, img);
                }
            }
            if (BorderStyle == BorderStyle.FixedSingle)
            {
                using (var pen = new Pen(Color.FromArgb(64, 64, 64)))
                    g.DrawRectangle(pen, 0, 0, Width - 1, Height - 1);
            }
        }

        private void DrawFit(Graphics g, Image img)
        {
            int iw = img.Width, ih = img.Height;
            if (iw <= 0 || ih <= 0 || Width <= 0 || Height <= 0) return;
            float scale = Math.Min((float)Width / iw, (float)Height / ih);
            int dw = Math.Max(1, (int)Math.Round(iw * scale));
            int dh = Math.Max(1, (int)Math.Round(ih * scale));
            int dx = (Width - dw) / 2;
            int dy = (Height - dh) / 2;
            g.DrawImage(img, dx, dy, dw, dh);
        }
    }

    static class Program
    {
        [STAThread]
        static void Main(string[] args)
        {
            string startupAction = "";
            if (args != null)
            {
                foreach (string a in args)
                {
                    if (a != null && a.StartsWith("--run-action=", StringComparison.OrdinalIgnoreCase))
                    {
                        string act = a.Substring("--run-action=".Length).Trim();
                        if (act == "open-card.ps1" || act == "close-card.ps1" || act == "sync-covers-usb.ps1")
                            startupAction = act;
                    }
                }
            }
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm(startupAction));
        }
    }
}
