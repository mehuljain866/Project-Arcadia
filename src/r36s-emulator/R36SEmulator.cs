/* R36SEmulator.cs — Customizable R36S Hardware Emulator & Virtual USB Host PC Tester
 * Zero external dependencies (compiles with Windows .NET Framework 4.x csc.exe).
 *
 * Exact Keyboard Mapping:
 *   Arrows          -> D-Pad
 *   A / B / X / Y   -> Face buttons A / B / X / Y
 *   Q / P           -> L1 / R1
 *   W / O           -> L2 / R2
 *   Enter           -> START
 *   Backspace / Esc -> SELECT
 *   F               -> FN (2xF in Controller mode = backlight off, Hold F 3s = Task Manager)
 *   F + Enter       -> Toggle Xbox 360 XInput <-> Stream Deck HID
 *
 * Split Trackpad (below console screen):
 *   Left half drag  -> Left Analog Stick (LX / LY)
 *   Right half drag -> Right Analog Stick (RX / RY)
 */
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Net.Sockets;
using System.Text;
using System.Windows.Forms;

namespace R36SEmulator
{
    static class Program
    {
        [STAThread]
        static void Main(string[] args)
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            string shotOut = null;
            string initMode = null;
            for (int i = 0; i < args.Length; i++)
            {
                if (args[i] == "--screenshot" && i + 1 < args.Length) shotOut = args[++i];
                else if (args[i] == "--mode" && i + 1 < args.Length) initMode = args[++i];
            }
            Application.Run(new EmulatorForm(shotOut, initMode));
        }
    }

    public class HwProfile
    {
        public string Name;
        public string Arch;
        public string Soc;
        public string Gpu;
        public int RamMb;
        public int Cores;
        public int MaxMhz;
        public bool HasGpuSensor;
        public bool HasRtc;
        public bool HasConfigFs;
        public bool MirroredSticks;
    }

    public class EmulatorForm : Form
    {
        // Hardware profiles
        readonly HwProfile[] _profiles = new HwProfile[] {
            new HwProfile { Name = "R36S V2.7 (HiChip E3100)", Arch = "mipsel",  Soc = "HiChip E3100 74Kc", Gpu = "Software FB0", RamMb = 128,  Cores = 1, MaxMhz = 900,  HasGpuSensor = false, HasRtc = false, HasConfigFs = true,  MirroredSticks = true  },
            new HwProfile { Name = "GA36-MB (Allwinner A33)",  Arch = "armv7hf", Soc = "Allwinner A33 A7",  Gpu = "Mali-400 MP2", RamMb = 512,  Cores = 4, MaxMhz = 1200, HasGpuSensor = false, HasRtc = true,  HasConfigFs = true,  MirroredSticks = false },
            new HwProfile { Name = "R36S / R36H (RK3326)",     Arch = "aarch64", Soc = "Rockchip RK3326",   Gpu = "Mali-G31 MP2", RamMb = 1024, Cores = 4, MaxMhz = 1300, HasGpuSensor = true,  HasRtc = true,  HasConfigFs = true,  MirroredSticks = false },
            new HwProfile { Name = "Custom Hardware",          Arch = "custom",  Soc = "Custom SoC",        Gpu = "Custom GPU",   RamMb = 512,  Cores = 2, MaxMhz = 1000, HasGpuSensor = true,  HasRtc = true,  HasConfigFs = true,  MirroredSticks = false }
        };

        // Live hardware state
        int _profIdx = 1; // default Allwinner A33 (current focus)
        int _ramMb = 512;
        int _cores = 4;
        int _cpuLoad = 18;
        int _batPct = 86;
        bool _charging = true;
        int _tempC = 41;
        bool _usbPlugged = true;
        bool _hasRtc = true;
        bool _hasBt = true;
        bool _backlightOff = false;
        bool _taskMgrOpen = false;
        int _tmTab = 0; // 0=CPU 1=MEM 2=GPU 3=BAT 4=HEAT 5=TASKS
        int _usbMode = 0; // 0=XInput, 1=DeckHID, 2=USBScreen, 3=MTP, 4=HostOTG

        // Input state
        readonly bool[] _btn = new bool[14];
        // 0:Up 1:Dn 2:Lt 3:Rt 4:A 5:B 6:X 7:Y 8:L1(Q) 9:R1(P) 10:L2(W) 11:R2(O) 12:SEL 13:ST
        bool _fnHeld = false;
        DateTime _fnDownAt = DateTime.MinValue;
        DateTime _fnLastTap = DateTime.MinValue;
        bool _fnLongFired = false;
        bool _fnChord = false;

        // Analog sticks (-1.0 .. +1.0)
        float _lx = 0f, _ly = 0f, _rx = 0f, _ry = 0f;
        int _dragHalf = -1; // -1=none, 0=left, 1=right

        // Histories for Task Manager sparklines (60 samples)
        readonly int[] _hCpu = new int[60];
        readonly int[] _hMem = new int[60];
        readonly int[] _hGpu = new int[60];
        readonly int[] _hBat = new int[60];
        readonly int[] _hHeat = new int[60];
        int _hIdx = 0;
        int _tickCnt = 0;
        int _pktCount = 0;
        readonly Random _rng = new Random();
        readonly List<string> _usbLog = new List<string>();
        DateTime _bootAt = DateTime.UtcNow;

        // Controls
        Panel _screenBox;
        Panel _padBox;
        Panel _usbBox;
        ComboBox _cmbProfile, _cmbUsbMode;
        NumericUpDown _numRam, _numCores;
        TrackBar _trkBat, _trkCpu, _trkTemp;
        CheckBox _chkUsb, _chkChg, _chkRtc, _chkBt;
        Button _btnBacklight, _btnTaskMgr, _btnQemu, _btnScreenTest;
        TextBox _txtUsbLog;
        Label _lblBat, _lblCpu, _lblTemp, _lblFnHint;
        Timer _tmr;

        readonly string _shotOut;
        readonly string _initMode;
        int _shotFrames = 0;

        // Colors
        readonly Color C_BG = Color.FromArgb(18, 20, 26);
        readonly Color C_CARD = Color.FromArgb(26, 29, 38);
        readonly Color C_HI = Color.FromArgb(38, 43, 56);
        readonly Color C_BORDER = Color.FromArgb(58, 66, 84);
        readonly Color C_TEXT = Color.FromArgb(240, 243, 248);
        readonly Color C_MUTED = Color.FromArgb(150, 160, 180);
        readonly Color C_MINT = Color.FromArgb(71, 215, 172);
        readonly Color C_YELLOW = Color.FromArgb(255, 224, 102);
        readonly Color C_BLUE = Color.FromArgb(77, 171, 247);
        readonly Color C_CORAL = Color.FromArgb(255, 107, 107);
        readonly Color C_PURPLE = Color.FromArgb(177, 151, 252);

        public EmulatorForm(string shotOut, string initMode)
        {
            _shotOut = shotOut;
            _initMode = initMode;
            for (int i = 0; i < 60; i++)
            {
                _hCpu[i] = 18 + (i % 7 == 0 ? 12 : i % 5);
                _hMem[i] = 42;
                _hGpu[i] = 8;
                _hBat[i] = 86;
                _hHeat[i] = 41;
            }

            Text = "Project Arcadia — R36S Hardware Emulator & Virtual USB Tester";
            Size = new Size(1240, 790);
            MinimumSize = new Size(1200, 760);
            StartPosition = FormStartPosition.CenterScreen;
            BackColor = C_BG;
            ForeColor = C_TEXT;
            Font = new Font("Segoe UI", 8.8f);
            KeyPreview = true;
            DoubleBuffered = true;

            BuildUI();
            ApplyProfile(1, false);
            LogUsb("[USB] Virtual Host PC ready (no Tiny11 VM required!).");
            LogUsb("[USB] Enumerated: 045E:028E Microsoft Xbox 360 Controller (xusb22.sys)");

            if (_initMode == "taskmgr") { _taskMgrOpen = true; _tmTab = 0; }
            else if (_initMode == "deck") { _usbMode = 1; _cmbUsbMode.SelectedIndex = 1; }

            KeyDown += OnEmuKeyDown;
            KeyUp += OnEmuKeyUp;

            _tmr = new Timer { Interval = 33 }; // ~30 FPS responsive UI & USB packet pump
            _tmr.Tick += OnTick;
            _tmr.Start();
        }

        void BuildUI()
        {
            // Top bar
            Panel top = new Panel { Dock = DockStyle.Top, Height = 50, BackColor = C_YELLOW };
            Label ttl = new Label
            {
                Text = "R36S HARDWARE EMULATOR  &  VIRTUAL USB TESTER",
                Location = new Point(16, 7), AutoSize = true, UseMnemonic = false,
                Font = new Font("Segoe UI", 12.5f, FontStyle.Bold), ForeColor = Color.FromArgb(17, 17, 17)
            };
            Label sub = new Label
            {
                Text = "Arrows=D-Pad  |  Q/P=L1/R1  |  W/O=L2/R2  |  A/B/X/Y=Face  |  F=FN (Hold 3s=TaskMgr, 2xF=Backlight)  |  Split Trackpad=L/R Sticks",
                Location = new Point(18, 30), AutoSize = true, UseMnemonic = false,
                Font = new Font("Segoe UI", 7.8f, FontStyle.Bold), ForeColor = Color.FromArgb(40, 40, 40)
            };
            top.Controls.AddRange(new Control[] { ttl, sub });
            Controls.Add(top);

            // LEFT COLUMN: 640x480 Screen + Split Trackpad
            _screenBox = new BufferedPanel { Location = new Point(16, 62), Size = new Size(640, 480), BackColor = Color.Black, BorderStyle = BorderStyle.FixedSingle };
            _screenBox.Paint += PaintConsoleScreen;
            Controls.Add(_screenBox);

            Label tpLbl = new Label
            {
                Text = "SPLIT TRACKPAD — Left half = Left Stick (LX/LY)  |  Right half = Right Stick (RX/RY)  |  Release to center",
                Location = new Point(16, 548), Size = new Size(640, 18), ForeColor = C_MUTED, Font = new Font("Segoe UI", 7.6f, FontStyle.Bold)
            };
            Controls.Add(tpLbl);

            _padBox = new BufferedPanel { Location = new Point(16, 568), Size = new Size(640, 166), BackColor = C_CARD, BorderStyle = BorderStyle.FixedSingle };
            _padBox.Paint += PaintTrackpad;
            _padBox.MouseDown += PadMouseDown;
            _padBox.MouseMove += PadMouseMove;
            _padBox.MouseUp += (s, e) => { _dragHalf = -1; _lx = _ly = _rx = _ry = 0f; _padBox.Invalidate(); };
            _padBox.MouseLeave += (s, e) => { if (_dragHalf != -1) { _dragHalf = -1; _lx = _ly = _rx = _ry = 0f; _padBox.Invalidate(); } };
            Controls.Add(_padBox);

            // RIGHT COLUMN: Hardware Customizer + Virtual USB Host PC Tester
            GroupBox gbHw = new GroupBox
            {
                Text = "  CUSTOMIZABLE R36S HARDWARE  ", Location = new Point(672, 58), Size = new Size(540, 224),
                ForeColor = C_MINT, Font = new Font("Segoe UI", 8.2f, FontStyle.Bold)
            };
            Label lProf = new Label { Text = "Profile:", Location = new Point(12, 26), AutoSize = true, ForeColor = C_TEXT };
            _cmbProfile = new ComboBox { Location = new Point(66, 22), Size = new Size(240, 24), DropDownStyle = ComboBoxStyle.DropDownList, BackColor = C_CARD, ForeColor = C_TEXT };
            foreach (var p in _profiles) _cmbProfile.Items.Add(p.Name);
            _cmbProfile.SelectedIndex = _profIdx;
            _cmbProfile.SelectedIndexChanged += (s, e) => ApplyProfile(_cmbProfile.SelectedIndex, true);

            Label lRam = new Label { Text = "RAM (MB):", Location = new Point(318, 26), AutoSize = true, ForeColor = C_TEXT };
            _numRam = new NumericUpDown { Location = new Point(386, 23), Size = new Size(66, 23), Minimum = 64, Maximum = 4096, Increment = 64, Value = 512, BackColor = C_CARD, ForeColor = C_TEXT };
            _numRam.ValueChanged += (s, e) => { _ramMb = (int)_numRam.Value; };

            Label lCor = new Label { Text = "Cores:", Location = new Point(458, 26), AutoSize = true, ForeColor = C_TEXT };
            _numCores = new NumericUpDown { Location = new Point(500, 23), Size = new Size(34, 23), Minimum = 1, Maximum = 8, Value = 4, BackColor = C_CARD, ForeColor = C_TEXT };
            _numCores.ValueChanged += (s, e) => { _cores = (int)_numCores.Value; };

            _lblBat = new Label { Text = "Battery: 86%", Location = new Point(12, 60), Size = new Size(92, 18), ForeColor = C_TEXT };
            _trkBat = new TrackBar { Location = new Point(104, 54), Size = new Size(160, 28), Minimum = 0, Maximum = 100, Value = 86, TickStyle = TickStyle.None };
            _trkBat.Scroll += (s, e) => { _batPct = _trkBat.Value; _lblBat.Text = "Battery: " + _batPct + "%"; };

            _lblCpu = new Label { Text = "CPU Load: 18%", Location = new Point(276, 60), Size = new Size(100, 18), ForeColor = C_TEXT };
            _trkCpu = new TrackBar { Location = new Point(376, 54), Size = new Size(154, 28), Minimum = 1, Maximum = 100, Value = 18, TickStyle = TickStyle.None };
            _trkCpu.Scroll += (s, e) => { _cpuLoad = _trkCpu.Value; _lblCpu.Text = "CPU Load: " + _cpuLoad + "%"; };

            _lblTemp = new Label { Text = "Heat: 41 C", Location = new Point(12, 96), Size = new Size(92, 18), ForeColor = C_TEXT };
            _trkTemp = new TrackBar { Location = new Point(104, 90), Size = new Size(160, 28), Minimum = 25, Maximum = 95, Value = 41, TickStyle = TickStyle.None };
            _trkTemp.Scroll += (s, e) => { _tempC = _trkTemp.Value; _lblTemp.Text = "Heat: " + _tempC + " C"; };

            _chkUsb = new CheckBox { Text = "USB Cable Plugged", Location = new Point(280, 96), Size = new Size(135, 20), Checked = true, ForeColor = C_TEXT };
            _chkUsb.CheckedChanged += (s, e) => { _usbPlugged = _chkUsb.Checked; LogUsb(_usbPlugged ? "[USB] Cable ATTACHED -> Host PC" : "[USB] Cable DETACHED"); };

            _chkChg = new CheckBox { Text = "Charging", Location = new Point(422, 96), Size = new Size(90, 20), Checked = true, ForeColor = C_TEXT };
            _chkChg.CheckedChanged += (s, e) => { _charging = _chkChg.Checked; };

            _chkRtc = new CheckBox { Text = "RTC Clock Valid", Location = new Point(14, 130), Size = new Size(122, 20), Checked = true, ForeColor = C_TEXT };
            _chkRtc.CheckedChanged += (s, e) => { _hasRtc = _chkRtc.Checked; };

            _chkBt = new CheckBox { Text = "BT / Wi-Fi Dongle", Location = new Point(144, 130), Size = new Size(134, 20), Checked = true, ForeColor = C_TEXT };
            _chkBt.CheckedChanged += (s, e) => { _hasBt = _chkBt.Checked; };

            _lblFnHint = new Label { Text = "FN: Idle", Location = new Point(286, 131), Size = new Size(240, 20), ForeColor = C_YELLOW, Font = new Font("Consolas", 8.2f, FontStyle.Bold) };

            _btnBacklight = MkBtn("2xFN: Backlight OFF", 12, 166, 140, 38, C_HI, C_TEXT);
            _btnBacklight.Click += (s, e) => ToggleBacklight();

            _btnTaskMgr = MkBtn("Task Mgr (Hold F 3s)", 158, 166, 146, 38, C_MINT, Color.Black);
            _btnTaskMgr.Click += (s, e) => { _taskMgrOpen = !_taskMgrOpen; _screenBox.Invalidate(); };

            _btnQemu = MkBtn("Boot Real A33 Linux VM", 310, 166, 216, 38, C_BLUE, Color.Black);
            _btnQemu.Click += (s, e) => LaunchRealArmVm();

            gbHw.Controls.AddRange(new Control[] {
                lProf, _cmbProfile, lRam, _numRam, lCor, _numCores,
                _lblBat, _trkBat, _lblCpu, _trkCpu, _lblTemp, _trkTemp,
                _chkUsb, _chkChg, _chkRtc, _chkBt, _lblFnHint,
                _btnBacklight, _btnTaskMgr, _btnQemu
            });
            Controls.Add(gbHw);

            // Virtual USB Host PC Tester
            GroupBox gbUsb = new GroupBox
            {
                Text = "  VIRTUAL USB HOST PC TESTER (replaces Tiny11 VM)  ", Location = new Point(672, 290), Size = new Size(540, 444),
                ForeColor = C_YELLOW, Font = new Font("Segoe UI", 8.2f, FontStyle.Bold)
            };
            Label lMode = new Label { Text = "USB Gadget Mode:", Location = new Point(12, 26), AutoSize = true, ForeColor = C_TEXT };
            _cmbUsbMode = new ComboBox { Location = new Point(124, 22), Size = new Size(268, 24), DropDownStyle = ComboBoxStyle.DropDownList, BackColor = C_CARD, ForeColor = C_TEXT };
            _cmbUsbMode.Items.AddRange(new object[] {
                "Xbox 360 XInput (045E:028E / xusb22.sys)",
                "Stream Deck HID (FN+START Macros)",
                "USB 2nd Screen (TCP :7474 loopback)",
                "USB-C MTP Storage (Arcadia OS)",
                "USB Host Mode (OTG Peripheral)"
            });
            _cmbUsbMode.SelectedIndex = 0;
            _cmbUsbMode.SelectedIndexChanged += (s, e) => OnUsbModeChanged(_cmbUsbMode.SelectedIndex);

            _btnScreenTest = MkBtn("Test :7474", 400, 20, 126, 26, C_PURPLE, Color.Black);
            _btnScreenTest.Click += (s, e) => TestLoopback7474();

            _usbBox = new BufferedPanel { Location = new Point(12, 54), Size = new Size(514, 232), BackColor = Color.FromArgb(14, 16, 22), BorderStyle = BorderStyle.FixedSingle };
            _usbBox.Paint += PaintUsbInspector;

            _txtUsbLog = new TextBox
            {
                Location = new Point(12, 294), Size = new Size(514, 136), Multiline = true, ReadOnly = true,
                ScrollBars = ScrollBars.Vertical, BackColor = Color.FromArgb(12, 14, 18), ForeColor = C_MINT,
                Font = new Font("Consolas", 8.0f), BorderStyle = BorderStyle.FixedSingle
            };

            gbUsb.Controls.AddRange(new Control[] { lMode, _cmbUsbMode, _btnScreenTest, _usbBox, _txtUsbLog });
            Controls.Add(gbUsb);
        }

        Button MkBtn(string txt, int x, int y, int w, int h, Color bg, Color fg)
        {
            return new Button
            {
                Text = txt, Location = new Point(x, y), Size = new Size(w, h),
                FlatStyle = FlatStyle.Flat, BackColor = bg, ForeColor = fg,
                Font = new Font("Segoe UI", 8.0f, FontStyle.Bold), TabStop = false
            };
        }

        void ApplyProfile(int idx, bool log)
        {
            _profIdx = idx;
            var p = _profiles[idx];
            _ramMb = p.RamMb;
            _cores = p.Cores;
            _hasRtc = p.HasRtc;
            _numRam.Value = Math.Max(_numRam.Minimum, Math.Min(_numRam.Maximum, p.RamMb));
            _numCores.Value = Math.Max(_numCores.Minimum, Math.Min(_numCores.Maximum, p.Cores));
            _chkRtc.Checked = p.HasRtc;
            if (log) LogUsb("[HW] Switched to " + p.Name + " (" + p.Arch + ", " + _ramMb + " MB, " + _cores + "C)");
            _screenBox.Invalidate();
            _usbBox.Invalidate();
        }

        void OnUsbModeChanged(int m)
        {
            _usbMode = m;
            string[] desc = {
                "045E:028E Microsoft Xbox 360 Controller (xusb22.sys)",
                "1D6B:0104 Arcadia Stream Deck HID (hidusb.sys)",
                "1D6B:0104 Arcadia USB Screen Net RNDIS (10.42.0.2:7474)",
                "1D6B:0104 Arcadia OS MTP Storage (umtprd / wpdmtp.inf)",
                "OTG Host Mode — waiting for external USB controller/dongle"
            };
            LogUsb("[USB] Mode -> " + desc[m]);
            _screenBox.Invalidate();
            _usbBox.Invalidate();
        }

        void ToggleBacklight()
        {
            _backlightOff = !_backlightOff;
            _btnBacklight.Text = _backlightOff ? "2xFN: Backlight ON" : "2xFN: Backlight OFF";
            LogUsb(_backlightOff
                ? "[BL] All /sys/class/backlight/* -> 0 (screen OFF, inputs KEEP WORKING!)"
                : "[BL] Backlight restored");
            _screenBox.Invalidate();
        }

        void LogUsb(string line)
        {
            string entry = DateTime.Now.ToString("HH:mm:ss") + " " + line;
            _usbLog.Add(entry);
            if (_usbLog.Count > 120) _usbLog.RemoveAt(0);
            if (_txtUsbLog != null)
            {
                _txtUsbLog.Text = string.Join("\r\n", _usbLog);
                _txtUsbLog.SelectionStart = _txtUsbLog.Text.Length;
                _txtUsbLog.ScrollToCaret();
            }
        }

        void TestLoopback7474()
        {
            try
            {
                using (var c = new TcpClient())
                {
                    var ar = c.BeginConnect("127.0.0.1", 7474, null, null);
                    if (ar.AsyncWaitHandle.WaitOne(250))
                    {
                        c.EndConnect(ar);
                        LogUsb("[SCREEN] Connected to Manager TCP 127.0.0.1:7474!");
                    }
                    else LogUsb("[SCREEN] TCP :7474 not listening (open Manager > SCREEN tab first).");
                }
            }
            catch (Exception ex) { LogUsb("[SCREEN] :7474 unreachable: " + ex.Message); }
        }

        void LaunchRealArmVm()
        {
            string qemu = @"C:\Program Files\qemu\qemu-system-arm.exe";
            string vm = @"C:\Users\mehul\.gemini\antigravity\brain\9ad1d855-bfde-4665-a871-db6c1026d7d4\scratch\arm_vm";
            if (!File.Exists(qemu) || !File.Exists(Path.Combine(vm, "vmlinuz-lts")))
            {
                LogUsb("[VM] QEMU ARM or vmlinuz-lts not found on this PC.");
                return;
            }
            string arcInit = Path.Combine(vm, "initramfs-arcadia.gz");
            bool useArc = File.Exists(arcInit);
            string initrd = useArc ? arcInit : Path.Combine(vm, "initramfs-lts");
            string rdinit = useArc ? "/init_arc quiet" : "/init";
            try
            {
                var psi = new ProcessStartInfo(qemu,
                    string.Format("-M virt -cpu cortex-a7 -m {0} -smp {1} -kernel \"{2}\" -initrd \"{3}\" -append \"console=ttyAMA0 rdinit={4}\" -nographic",
                        _ramMb, _cores, Path.Combine(vm, "vmlinuz-lts"), initrd, rdinit))
                {
                    UseShellExecute = true
                };
                Process.Start(psi);
                LogUsb("[VM] Booted real Cortex-A7 ARMv7 Arcadia VM (-m " + _ramMb + " MB, -smp " + _cores + ", rdinit=" + rdinit + ")");
            }
            catch (Exception ex) { LogUsb("[VM] Launch error: " + ex.Message); }
        }

        // Trackpad handling (split left/right halves)
        void PadMouseDown(object s, MouseEventArgs e)
        {
            _dragHalf = (e.X < _padBox.Width / 2) ? 0 : 1;
            UpdateStickFromMouse(e.X, e.Y);
        }
        void PadMouseMove(object s, MouseEventArgs e)
        {
            if (_dragHalf != -1) UpdateStickFromMouse(e.X, e.Y);
        }
        void UpdateStickFromMouse(int mx, int my)
        {
            int hw = _padBox.Width / 2;
            float cx = (_dragHalf == 0) ? hw / 2f : hw + hw / 2f;
            float cy = _padBox.Height / 2f;
            float r = Math.Min(hw, _padBox.Height) * 0.39f;
            float dx = (mx - cx) / r;
            float dy = (my - cy) / r;
            float len = (float)Math.Sqrt(dx * dx + dy * dy);
            if (len > 1f) { dx /= len; dy /= len; }
            if (_dragHalf == 0) { _lx = dx; _ly = dy; }
            else { _rx = dx; _ry = dy; }
            _padBox.Invalidate();
            _usbBox.Invalidate();
        }

        // Exact keymap: Arrows=D-Pad, A/B/X/Y, Q/P=L1/R1, W/O=L2/R2, Enter=START, Back/Esc=SELECT, F=FN
        void MapKey(Keys k, bool down)
        {
            int bi = -1;
            switch (k)
            {
                case Keys.Up:    bi = 0; break;
                case Keys.Down:  bi = 1; break;
                case Keys.Left:  bi = 2; break;
                case Keys.Right: bi = 3; break;
                case Keys.A:     bi = 4; break;
                case Keys.B:     bi = 5; break;
                case Keys.X:     bi = 6; break;
                case Keys.Y:     bi = 7; break;
                case Keys.Q:     bi = 8; break; // L1
                case Keys.P:     bi = 9; break; // R1
                case Keys.W:     bi = 10; break; // L2
                case Keys.O:     bi = 11; break; // R2
                case Keys.Back:
                case Keys.Escape: bi = 12; break; // SELECT
                case Keys.Enter:  bi = 13; break; // START
                case Keys.F:
                    HandleFnKey(down);
                    return;
            }
            if (bi >= 0)
            {
                if (down && _fnHeld) _fnChord = true;
                if (down && _btn[bi] == false)
                {
                    if (_taskMgrOpen)
                    {
                        if (bi == 0 || bi == 8) _tmTab = (_tmTab + 5) % 6;
                        else if (bi == 1 || bi == 9) _tmTab = (_tmTab + 1) % 6;
                        else if (bi == 4 || bi == 5) _taskMgrOpen = false;
                    }
                    else if (_fnHeld && bi == 13) // FN+START switches Pad <-> Deck
                    {
                        int next = (_usbMode == 0) ? 1 : 0;
                        _cmbUsbMode.SelectedIndex = next;
                    }
                    else if (_usbMode == 1 && !_taskMgrOpen)
                    {
                        string[] macros = { "UP", "DOWN", "LEFT", "RIGHT", "PLAY/PAUSE (MEDIA 0xCD)", "LOCK PC (Win+L)", "COPY (Ctrl+C)", "PASTE (Ctrl+V)", "L1", "R1", "L2", "R2", "SEL", "START" };
                        LogUsb("[HID] Deck macro -> " + macros[bi]);
                    }
                }
                _btn[bi] = down;
                _screenBox.Invalidate();
                _usbBox.Invalidate();
            }
        }

        void HandleFnKey(bool down)
        {
            var now = DateTime.UtcNow;
            if (down && !_fnHeld)
            {
                _fnHeld = true;
                _fnDownAt = now;
                _fnLongFired = false;
                _fnChord = false;
            }
            else if (!down && _fnHeld)
            {
                _fnHeld = false;
                double heldMs = (now - _fnDownAt).TotalMilliseconds;
                if (!_fnLongFired && !_fnChord && heldMs < 400)
                {
                    double gap = (now - _fnLastTap).TotalMilliseconds;
                    if (_fnLastTap != DateTime.MinValue && gap >= 40 && gap <= 450)
                    {
                        _fnLastTap = DateTime.MinValue;
                        ToggleBacklight();
                    }
                    else _fnLastTap = now;
                }
                _lblFnHint.Text = "FN: Idle";
            }
        }

        void OnEmuKeyDown(object s, KeyEventArgs e)
        {
            if (ActiveControl is NumericUpDown) return;
            MapKey(e.KeyCode, true);
            if (e.KeyCode == Keys.Up || e.KeyCode == Keys.Down || e.KeyCode == Keys.Left || e.KeyCode == Keys.Right || e.KeyCode == Keys.Q || e.KeyCode == Keys.P || e.KeyCode == Keys.W || e.KeyCode == Keys.O || e.KeyCode == Keys.F)
                e.Handled = true;
        }
        void OnEmuKeyUp(object s, KeyEventArgs e) { MapKey(e.KeyCode, false); }

        void OnTick(object s, EventArgs e)
        {
            _tickCnt++;
            if (_fnHeld && !_fnChord && !_fnLongFired)
            {
                double ms = (DateTime.UtcNow - _fnDownAt).TotalMilliseconds;
                _lblFnHint.Text = "FN held: " + (ms / 1000.0).ToString("0.0") + "s / 3.0s";
                if (ms >= 3000)
                {
                    _fnLongFired = true;
                    _taskMgrOpen = !_taskMgrOpen;
                    LogUsb(_taskMgrOpen ? "[OS] 3s FN hold -> Task Manager OPENED (game paused via SIGSTOP)" : "[OS] Task Manager closed (SIGCONT)");
                }
            }
            if (_usbPlugged && _usbMode <= 1) _pktCount++;

            if (_tickCnt % 15 == 0) // update sparklines ~2 Hz
            {
                _hIdx = (_hIdx + 1) % 60;
                int jitter = _rng.Next(-3, 5);
                _hCpu[_hIdx] = Math.Max(1, Math.Min(100, _cpuLoad + jitter));
                _hMem[_hIdx] = Math.Max(5, Math.Min(98, 22 + (12800 / Math.Max(128, _ramMb))));
                _hGpu[_hIdx] = _profiles[_profIdx].HasGpuSensor ? Math.Max(0, Math.Min(100, _cpuLoad / 2 + _rng.Next(0, 8))) : 0;
                _hBat[_hIdx] = _batPct;
                _hHeat[_hIdx] = _tempC;
            }

            _screenBox.Invalidate();
            _usbBox.Invalidate();

            // Automated QA screenshot mode
            if (!string.IsNullOrEmpty(_shotOut))
            {
                _shotFrames++;
                if (_shotFrames == 12)
                {
                    // Showcase active button & stick states in automated screenshot
                    _btn[4] = true; // A
                    _btn[8] = true; // L1 (Q)
                    _btn[11] = true; // R2 (O)
                    _lx = 0.65f; _ly = -0.35f;
                    _rx = -0.45f; _ry = 0.25f;
                }
                if (_shotFrames == 16)
                {
                    using (var bmp = new Bitmap(Width, Height))
                    {
                        DrawToBitmap(bmp, new Rectangle(0, 0, Width, Height));
                        bmp.Save(_shotOut, System.Drawing.Imaging.ImageFormat.Png);
                    }
                    Close();
                }
            }
        }

        // Build exact 20-byte Xbox 360 Wired XInput report (045E:028E)
        byte[] BuildXInputReport()
        {
            byte b0 = 0, b1 = 0;
            if (_btn[0]) b0 |= 0x01; // DPAD_UP
            if (_btn[1]) b0 |= 0x02; // DPAD_DOWN
            if (_btn[2]) b0 |= 0x04; // DPAD_LEFT
            if (_btn[3]) b0 |= 0x08; // DPAD_RIGHT
            if (_btn[13]) b0 |= 0x10; // START
            if (_btn[12]) b0 |= 0x20; // BACK/SELECT
            if (_btn[8]) b1 |= 0x01; // LB / L1 (Q)
            if (_btn[9]) b1 |= 0x02; // RB / R1 (P)
            if (_fnHeld) b1 |= 0x04; // GUIDE / FN
            if (_btn[4]) b1 |= 0x10; // A
            if (_btn[5]) b1 |= 0x20; // B
            if (_btn[6]) b1 |= 0x40; // X
            if (_btn[7]) b1 |= 0x80; // Y
            byte lt = _btn[10] ? (byte)255 : (byte)0; // L2 (W)
            byte rt = _btn[11] ? (byte)255 : (byte)0; // R2 (O)
            short lx = (short)Math.Max(-32767, Math.Min(32767, (int)(_lx * 32767f)));
            short ly = (short)Math.Max(-32767, Math.Min(32767, (int)(-_ly * 32767f)));
            short rx = (short)Math.Max(-32767, Math.Min(32767, (int)(_rx * 32767f)));
            short ry = (short)Math.Max(-32767, Math.Min(32767, (int)(-_ry * 32767f)));
            return new byte[] {
                0x00, 0x14, b0, b1, lt, rt,
                (byte)(lx & 0xFF), (byte)((lx >> 8) & 0xFF),
                (byte)(ly & 0xFF), (byte)((ly >> 8) & 0xFF),
                (byte)(rx & 0xFF), (byte)((rx >> 8) & 0xFF),
                (byte)(ry & 0xFF), (byte)((ry >> 8) & 0xFF),
                0, 0, 0, 0, 0, 0
            };
        }

        // Paint 640x480 handheld screen
        void PaintConsoleScreen(object s, PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            if (_backlightOff)
            {
                g.Clear(Color.Black);
                using (var f = new Font("Consolas", 8.5f))
                using (var b = new SolidBrush(Color.FromArgb(46, 52, 66)))
                    g.DrawString("BACKLIGHT OFF (inputs & USB XInput still active!) — double-tap F to wake", f, b, 26, 228);
                return;
            }
            if (_taskMgrOpen)
            {
                PaintTaskManager(g);
                return;
            }

            // Active Controller / Stream Deck / HOME UI
            g.Clear(Color.FromArgb(20, 22, 30));
            using (var topB = new SolidBrush(Color.FromArgb(28, 32, 44))) g.FillRectangle(topB, 0, 0, 640, 38);
            var p = _profiles[_profIdx];
            string clk = _hasRtc ? DateTime.Now.ToString("HH:mm") + "  " : "";
            string hdr = p.Name + "  |  " + _ramMb + " MB  |  " + _cores + "C";
            g.DrawString(hdr, new Font("Segoe UI", 9.5f, FontStyle.Bold), Brushes.White, 14, 10);
            g.DrawString(clk + _batPct + "%" + (_charging ? "+" : ""), new Font("Consolas", 9.5f, FontStyle.Bold), new SolidBrush(C_MINT), 515, 11);

            string modeTitle = _usbMode == 0 ? "XBOX 360 WIRED XINPUT (045E:028E)"
                             : _usbMode == 1 ? "STREAM DECK MODE (FN + START)"
                             : _usbMode == 2 ? "USB 2ND SCREEN (TCP :7474)"
                             : _usbMode == 3 ? "USB-C MTP STORAGE (ARCADIA OS)"
                             : "USB HOST MODE (OTG)";
            g.DrawString(modeTitle, new Font("Segoe UI", 11f, FontStyle.Bold), new SolidBrush(C_YELLOW), 20, 56);

            // Draw visual console button highlights matching exact live keys
            DrawKeyCap(g, 40,  106, 74, 34, "L1 (Q)", _btn[8], C_BLUE);
            DrawKeyCap(g, 124, 106, 74, 34, "L2 (W)", _btn[10], C_PURPLE);
            DrawKeyCap(g, 442, 106, 74, 34, "R2 (O)", _btn[11], C_PURPLE);
            DrawKeyCap(g, 526, 106, 74, 34, "R1 (P)", _btn[9], C_BLUE);

            // D-Pad
            DrawKeyCap(g, 104, 184, 52, 46, "UP", _btn[0], C_MINT);
            DrawKeyCap(g, 104, 286, 52, 46, "DN", _btn[1], C_MINT);
            DrawKeyCap(g, 48,  235, 52, 46, "LT", _btn[2], C_MINT);
            DrawKeyCap(g, 160, 235, 52, 46, "RT", _btn[3], C_MINT);

            // Center FN / SEL / START
            DrawKeyCap(g, 284, 224, 72, 40, "FN (F)", _fnHeld, C_YELLOW);
            DrawKeyCap(g, 240, 290, 74, 34, "SELECT", _btn[12], C_BLUE);
            DrawKeyCap(g, 326, 290, 74, 34, "START", _btn[13], C_BLUE);

            // Face ABXY
            DrawKeyCap(g, 482, 184, 52, 46, "Y", _btn[7], C_YELLOW);
            DrawKeyCap(g, 482, 286, 52, 46, "A", _btn[4], C_CORAL);
            DrawKeyCap(g, 426, 235, 52, 46, "X", _btn[6], C_BLUE);
            DrawKeyCap(g, 538, 235, 52, 46, "B", _btn[5], C_MINT);

            // Live stick dots on screen
            DrawMiniStick(g, 130, 392, _lx, _ly, "L-STICK");
            DrawMiniStick(g, 510, 392, _rx, _ry, "R-STICK");

            g.DrawString(_usbPlugged ? "CABLE: CONNECTED" : "CABLE: UNPLUGGED",
                new Font("Consolas", 9.0f, FontStyle.Bold),
                new SolidBrush(_usbPlugged ? C_MINT : C_CORAL), 248, 386);
            g.DrawString("Hold F 3s: Task Mgr   |   2xF: Screen Off", new Font("Segoe UI", 8.2f), new SolidBrush(C_MUTED), 210, 446);
        }

        void DrawKeyCap(Graphics g, int x, int y, int w, int h, string lbl, bool on, Color acc)
        {
            var rect = new Rectangle(x, y, w, h);
            using (var bg = new SolidBrush(on ? acc : Color.FromArgb(34, 39, 52))) g.FillRectangle(bg, rect);
            using (var pen = new Pen(on ? Color.White : C_BORDER, on ? 2 : 1)) g.DrawRectangle(pen, rect);
            var sf = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center };
            g.DrawString(lbl, new Font("Segoe UI", 8.5f, FontStyle.Bold), new SolidBrush(on ? Color.Black : C_TEXT), rect, sf);
        }

        void DrawMiniStick(Graphics g, int cx, int cy, float sx, float sy, string name)
        {
            g.FillEllipse(new SolidBrush(Color.FromArgb(30, 34, 46)), cx - 32, cy - 32, 64, 64);
            g.DrawEllipse(new Pen(C_BORDER, 2), cx - 32, cy - 32, 64, 64);
            int dx = cx + (int)(sx * 20), dy = cy + (int)(sy * 20);
            g.FillEllipse(new SolidBrush(C_MINT), dx - 10, dy - 10, 20, 20);
            g.DrawString(name, new Font("Consolas", 7.5f), new SolidBrush(C_MUTED), cx - 22, cy + 36);
        }

        // Paint authentic Arcadia Task Manager overlay (matching arcadia-taskmgr!)
        void PaintTaskManager(Graphics g)
        {
            g.Clear(Color.FromArgb(17, 19, 24));
            g.FillRectangle(new SolidBrush(Color.FromArgb(24, 27, 34)), 0, 0, 640, 38);
            var p = _profiles[_profIdx];
            g.DrawString(p.Name.ToUpper() + " — TASK MANAGER", new Font("Consolas", 10.5f, FontStyle.Bold), Brushes.White, 16, 10);
            g.DrawString("PAUSED VIA SIGSTOP", new Font("Consolas", 8.5f, FontStyle.Bold), new SolidBrush(C_CORAL), 495, 12);

            string[] tabs = { "CPU", "MEMORY", "GPU", "BATTERY", "HEAT", "TASKS" };
            int[] vals = { _hCpu[_hIdx], _hMem[_hIdx], _hGpu[_hIdx], _batPct, _tempC, 42 };
            string[] subs = { _hCpu[_hIdx] + "%", _hMem[_hIdx] + "%", p.HasGpuSensor ? _hGpu[_hIdx] + "%" : "N/A", _batPct + "%", _tempC + " C", "42" };
            Color[] cols = { C_MINT, C_BLUE, C_PURPLE, C_YELLOW, C_CORAL, C_BLUE };
            int[][] hists = { _hCpu, _hMem, _hGpu, _hBat, _hHeat, _hCpu };

            for (int i = 0; i < 6; i++)
            {
                int y = 48 + i * 64;
                bool sel = (i == _tmTab);
                g.FillRectangle(new SolidBrush(sel ? C_HI : C_CARD), 10, y, 160, 56);
                g.DrawRectangle(new Pen(sel ? cols[i] : C_BORDER), 10, y, 160, 56);
                if (sel) g.FillRectangle(new SolidBrush(cols[i]), 10, y, 4, 56);
                DrawSparkline(g, 20, y + 10, 48, 36, hists[i], cols[i]);
                g.DrawString(tabs[i], new Font("Consolas", 7.8f), new SolidBrush(C_MUTED), 76, y + 10);
                g.DrawString(subs[i], new Font("Consolas", 11.5f, FontStyle.Bold), new SolidBrush(sel ? cols[i] : C_TEXT), 76, y + 26);
            }

            g.DrawString(tabs[_tmTab], new Font("Consolas", 18f, FontStyle.Bold), Brushes.White, 188, 48);
            DrawSparkline(g, 188, 88, 434, 210, hists[_tmTab], cols[_tmTab]);

            var up = DateTime.UtcNow - _bootAt;
            g.DrawString("SOC: " + p.Soc + "   (" + _cores + " cores)", new Font("Consolas", 9.0f), new SolidBrush(C_TEXT), 188, 318);
            g.DrawString("RAM: " + _ramMb + " MB   (" + _hMem[_hIdx] + "% used)", new Font("Consolas", 9.0f), new SolidBrush(C_BLUE), 188, 344);
            g.DrawString("HEAT: " + _tempC + " C   |   BAT: " + _batPct + "%", new Font("Consolas", 9.0f), new SolidBrush(C_CORAL), 188, 370);
            g.DrawString("UP TIME: " + up.ToString(@"hh\:mm\:ss"), new Font("Consolas", 9.0f), new SolidBrush(C_MUTED), 188, 396);
            g.DrawString("Up/Dn Tab   A/B Resume   Hold F 3s Close", new Font("Consolas", 8.2f), new SolidBrush(C_MUTED), 16, 452);
        }

        void DrawSparkline(Graphics g, int x, int y, int w, int h, int[] hist, Color col)
        {
            g.FillRectangle(new SolidBrush(Color.FromArgb(20, 23, 30)), x, y, w, h);
            using (var gp = new Pen(Color.FromArgb(36, 42, 54)))
            {
                for (int i = 1; i <= 3; i++) { int gy = y + h - (h * i) / 4; g.DrawLine(gp, x, gy, x + w, gy); }
            }
            Point[] pts = new Point[62];
            pts[0] = new Point(x, y + h);
            for (int i = 0; i < 60; i++)
            {
                int v = hist[(_hIdx + 1 + i) % 60];
                int px = x + (i * w) / 59;
                int py = y + h - (Math.Max(0, Math.Min(100, v)) * (h - 4)) / 100 - 2;
                pts[i + 1] = new Point(px, py);
            }
            pts[61] = new Point(x + w, y + h);
            using (var fb = new SolidBrush(Color.FromArgb(55, col))) g.FillPolygon(fb, pts);
            Point[] linePts = new Point[60];
            Array.Copy(pts, 1, linePts, 0, 60);
            using (var lp = new Pen(col, 2)) g.DrawLines(lp, linePts);
            g.DrawRectangle(new Pen(C_BORDER), x, y, w, h);
        }

        // Paint Split Trackpad
        void PaintTrackpad(object s, PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.Clear(C_CARD);
            int hw = _padBox.Width / 2;
            g.DrawLine(new Pen(C_BORDER, 2), hw, 0, hw, _padBox.Height);
            PaintStickHalf(g, 0, hw, _lx, _ly, "LEFT ANALOG STICK (LX / LY)", C_MINT);
            PaintStickHalf(g, hw, hw, _rx, _ry, "RIGHT ANALOG STICK (RX / RY)", C_PURPLE);
        }

        void PaintStickHalf(Graphics g, int x0, int w, float sx, float sy, string label, Color col)
        {
            int cx = x0 + w / 2, cy = _padBox.Height / 2 + 4;
            int r = 56;
            g.FillEllipse(new SolidBrush(Color.FromArgb(20, 22, 30)), cx - r, cy - r, r * 2, r * 2);
            g.DrawEllipse(new Pen(C_BORDER, 2), cx - r, cy - r, r * 2, r * 2);
            g.DrawLine(new Pen(Color.FromArgb(44, 50, 64)), cx - r, cy, cx + r, cy);
            g.DrawLine(new Pen(Color.FromArgb(44, 50, 64)), cx, cy - r, cx, cy + r);
            int kx = cx + (int)(sx * (r - 14)), ky = cy + (int)(sy * (r - 14));
            g.FillEllipse(new SolidBrush(col), kx - 14, ky - 14, 28, 28);
            g.DrawString(label, new Font("Segoe UI", 7.6f, FontStyle.Bold), new SolidBrush(C_MUTED), x0 + 12, 8);
            short ix = (short)(sx * 32767f), iy = (short)(-sy * 32767f);
            g.DrawString(string.Format("X:{0,6}  Y:{1,6}", ix, iy), new Font("Consolas", 8.0f), new SolidBrush(col), x0 + 12, _padBox.Height - 22);
        }

        // Paint Virtual USB Host PC Inspector
        void PaintUsbInspector(object s, PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.Clear(Color.FromArgb(14, 16, 22));
            if (!_usbPlugged)
            {
                g.DrawString("USB CABLE UNPLUGGED — toggle 'USB Cable Plugged' above", new Font("Consolas", 9.5f, FontStyle.Bold), new SolidBrush(C_CORAL), 18, 102);
                return;
            }
            if (_usbMode == 0)
            {
                byte[] rep = BuildXInputReport();
                g.DrawString("XINPUT 045E:028E  |  xusb22.sys  |  Packets: " + _pktCount, new Font("Consolas", 8.6f, FontStyle.Bold), new SolidBrush(C_MINT), 12, 10);
                var sb = new StringBuilder();
                for (int i = 0; i < 14; i++) sb.Append(rep[i].ToString("X2") + " ");
                g.DrawString("REPORT: " + sb.ToString(), new Font("Consolas", 8.4f, FontStyle.Bold), new SolidBrush(C_YELLOW), 12, 34);

                DrawBar(g, 12, 66, 238, "LX", (_lx + 1f) / 2f, C_MINT);
                DrawBar(g, 264, 66, 238, "LY", (-_ly + 1f) / 2f, C_MINT);
                DrawBar(g, 12, 94, 238, "RX", (_rx + 1f) / 2f, C_PURPLE);
                DrawBar(g, 264, 94, 238, "RY", (-_ry + 1f) / 2f, C_PURPLE);
                DrawBar(g, 12, 122, 238, "LT (W)", _btn[10] ? 1f : 0f, C_BLUE);
                DrawBar(g, 264, 122, 238, "RT (O)", _btn[11] ? 1f : 0f, C_CORAL);

                string[] names = { "UP", "DN", "LT", "RT", "A", "B", "X", "Y", "L1", "R1", "L2", "R2", "SEL", "ST" };
                for (int i = 0; i < 14; i++)
                {
                    int bx = 12 + (i % 7) * 71;
                    int by = 158 + (i / 7) * 32;
                    DrawKeyCap(g, bx, by, 65, 25, names[i], _btn[i], C_MINT);
                }
            }
            else if (_usbMode == 1)
            {
                g.DrawString("STREAM DECK HID  |  1D6B:0104  |  hidusb.sys", new Font("Consolas", 9.0f, FontStyle.Bold), new SolidBrush(C_YELLOW), 12, 12);
                g.DrawString("Press any mapped key (A/B/X/Y/Q/P/W/O/Arrows) to emit HID macros!", new Font("Segoe UI", 8.5f), new SolidBrush(C_TEXT), 12, 42);
                g.DrawString("A -> MEDIA Play/Pause (0xCD)    B -> Win+L Lock PC", new Font("Consolas", 8.2f), new SolidBrush(C_MINT), 12, 82);
                g.DrawString("X -> Ctrl+C Copy                Y -> Ctrl+V Paste", new Font("Consolas", 8.2f), new SolidBrush(C_MINT), 12, 106);
                g.DrawString("Press FN + START (F + Enter) anytime to switch back to Xbox 360 XInput.", new Font("Segoe UI", 8.2f), new SolidBrush(C_MUTED), 12, 148);
            }
            else if (_usbMode == 2)
            {
                g.DrawString("USB 2ND SCREEN  |  RNDIS/ECM  |  10.42.0.2:7474", new Font("Consolas", 9.0f, FontStyle.Bold), new SolidBrush(C_PURPLE), 12, 12);
                g.DrawString("Click [Test :7474] above while Manager > SCREEN tab is open", new Font("Segoe UI", 8.6f), new SolidBrush(C_TEXT), 12, 46);
                g.DrawString("to verify real TCP loopback streaming on this PC.", new Font("Segoe UI", 8.6f), new SolidBrush(C_MUTED), 12, 70);
            }
            else if (_usbMode == 3)
            {
                g.DrawString("USB-C MTP STORAGE  |  Arcadia OS  |  umtprd", new Font("Consolas", 9.0f, FontStyle.Bold), new SolidBrush(C_BLUE), 12, 12);
                g.DrawString("Virtual PC mounted tree:\n  \\Games\\roms\\gba\\\n  \\Games\\covers\\gba\\\n  \\Games\\music\\\n  \\Games\\web\\ (.arcweb)\n  \\Games\\cinema\\", new Font("Consolas", 8.4f), new SolidBrush(C_TEXT), 12, 48);
            }
            else
            {
                g.DrawString("USB HOST MODE (OTG)  |  Peripheral attached: " + (_hasBt ? "BT/Wi-Fi Dongle" : "None"), new Font("Consolas", 8.6f, FontStyle.Bold), new SolidBrush(C_MINT), 12, 12);
                g.DrawString("PC gadget enumeration disabled while Host mode is active.", new Font("Segoe UI", 8.5f), new SolidBrush(C_MUTED), 12, 48);
            }
        }

        void DrawBar(Graphics g, int x, int y, int w, string lbl, float norm, Color col)
        {
            g.DrawString(lbl, new Font("Consolas", 7.8f, FontStyle.Bold), new SolidBrush(C_MUTED), x, y + 3);
            int bx = x + 48, bw = w - 48;
            g.FillRectangle(new SolidBrush(Color.FromArgb(30, 34, 46)), bx, y, bw, 18);
            g.FillRectangle(new SolidBrush(col), bx, y, (int)(bw * Math.Max(0f, Math.Min(1f, norm))), 18);
            g.DrawRectangle(new Pen(C_BORDER), bx, y, bw, 18);
        }
    }

    class BufferedPanel : Panel
    {
        public BufferedPanel() { DoubleBuffered = true; }
    }
}
