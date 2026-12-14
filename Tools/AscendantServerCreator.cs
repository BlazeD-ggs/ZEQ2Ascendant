using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows.Forms;

namespace AscendantServerCreator
{
    internal sealed class LocalizedComboBox : ComboBox
    {
        public void RefreshLabels() { RefreshItems(); }
    }

    internal sealed class MainForm : Form
    {
        private const int MaxServerPlayers = 60;
        private readonly string root;
        private readonly Color background = Color.FromArgb(8, 15, 31);
        private readonly Color panel = Color.FromArgb(18, 31, 54);
        private readonly Color cyan = Color.FromArgb(25, 184, 242);
        private readonly Color orange = Color.FromArgb(244, 145, 20);

        private ComboBox language, mode, map;
        private ComboBox botDifficulty;
        private TextBox hostname, motd, password, rcon, liveCommand;
        private NumericUpDown maxPlayers, port, koLimit, timeLimit, powerLevel,
            powerMaximum, roundLimit, roundTime, startDelay, restDelay,
            rotationStruggleRounds, rotationTeamRounds, rotationBRSoloRounds,
            rotationBRDuosRounds, randomMapInterval, autoFillTarget,
            battleRoyaleMinutes, battleRoyaleLobbyDelay,
            struggleRotationMinutes, teamLives, tournamentEntrants, tournamentSeconds;
        private CheckBox publicServer, pure, allowVote, friendlyFire,
            rotationEnabled, rotateStruggle, rotateTeamRounds, rotateBRSolo,
            rotateBRDuos, rotateTeamDuel, randomMaps, autoFill;
        private Button refreshMaps, save, start, sendCommand, restartServer;
        private Button selectAllMaps, clearMaps;
        private TabControl mainTabs;
        private TabPage serverTab, mapRotationTab, tournamentTab;
        private CheckBox manualTournament;
        private TextBox tournamentSeedNames;
        private Label tournamentHelp;
        private Label tournamentTitle;
        private CheckedListBox rotationMaps;
        private TabPage charactersTab;
        private FlowLayoutPanel characterStrip;
        private PictureBox characterPreview;
        private Label characterName, characterHelp;
        private Button characterLock;
        private string selectedCharacter = "";
        private bool characterBansDirty;
        private HashSet<string> bannedCharacters = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        private Label rotationMapTitle, rotationMapHelp;
        private Label title, subtitle, status;
        private Label lMode, lMap, lHostname, lMotd, lMaxPlayers, lPort,
            lPassword, lRcon, lKo, lTime, lPower, lPowerMax, lRoundLimit,
            lRoundTime, lStartDelay, lRestDelay, lRotationRounds,
            lRandomInterval, lAutoFillTarget, lDifficulty, lBRMinutes,
            lBRLobby, lLiveCommand, lStruggleRotationMinutes, lTeamLives,
            lTournamentEntrants, lTournamentSeconds;

        private string L(string es, string en, string pt) {
            return language.SelectedIndex == 2 ? pt : language.SelectedIndex == 1 ? en : es;
        }

        public MainForm()
        {
            string executable = Assembly.GetExecutingAssembly().Location;
            root = Path.GetDirectoryName(executable).TrimEnd(Path.DirectorySeparatorChar);
            Text = "ZEQ2 Ascendant - Server Creator";
            ClientSize = new Size(1340, 810);
            MinimumSize = new Size(700, 555);
            AutoScaleMode = AutoScaleMode.None;
            StartPosition = FormStartPosition.CenterScreen;
            BackColor = background;
            ForeColor = Color.White;
            Font = new Font("Segoe UI", 9.5f, FontStyle.Regular);
            DoubleBuffered = true;

            try { Icon = Icon.ExtractAssociatedIcon(executable); }
            catch { }

            BuildUi();
            LoadMaps();
            LoadSavedConfiguration();
            ApplyLanguage();
            Shown += delegate
            {
                FitToWorkingArea();
                ResetServerScroll();
            };
        }

        private void FitToWorkingArea()
        {
            Rectangle working = Screen.FromControl(this).WorkingArea;
            int width = Math.Min(1380, Math.Max(MinimumSize.Width, working.Width - 32));
            int height = Math.Min(860, Math.Max(MinimumSize.Height, working.Height - 32));

            if (WindowState == FormWindowState.Normal)
            {
                Size = new Size(width, height);
                Location = new Point(
                    working.Left + Math.Max(0, (working.Width - Width) / 2),
                    working.Top + Math.Max(0, (working.Height - Height) / 2));
            }
        }

        private void ResetServerScroll()
        {
            if (serverTab == null) return;
            serverTab.AutoScrollPosition = Point.Empty;
        }

        private Label MakeLabel(string text, int x, int y, int width)
        {
            Label label = new Label();
            label.Text = text;
            label.Location = new Point(x, y);
            label.Size = new Size(width, 22);
            label.ForeColor = Color.FromArgb(196, 216, 235);
            Controls.Add(label);
            return label;
        }

        private TextBox MakeTextBox(int x, int y, int width, bool secret)
        {
            TextBox box = new TextBox();
            box.Location = new Point(x, y);
            box.Size = new Size(width, 25);
            box.BackColor = Color.FromArgb(27, 43, 70);
            box.ForeColor = Color.White;
            box.BorderStyle = BorderStyle.FixedSingle;
            box.UseSystemPasswordChar = secret;
            Controls.Add(box);
            return box;
        }

        private ComboBox MakeCombo(int x, int y, int width)
        {
            ComboBox box = new LocalizedComboBox();
            box.Location = new Point(x, y);
            box.Size = new Size(width, 25);
            box.DropDownStyle = ComboBoxStyle.DropDownList;
            box.BackColor = Color.FromArgb(27, 43, 70);
            box.ForeColor = Color.White;
            box.FlatStyle = FlatStyle.Flat;
            Controls.Add(box);
            return box;
        }

        private NumericUpDown MakeNumber(int x, int y, int width, int min, int max, int value)
        {
            NumericUpDown number = new NumericUpDown();
            number.Location = new Point(x, y);
            number.Size = new Size(width, 25);
            number.Minimum = min;
            number.Maximum = max;
            number.Value = value;
            number.BackColor = Color.FromArgb(27, 43, 70);
            number.ForeColor = Color.White;
            number.BorderStyle = BorderStyle.FixedSingle;
            Controls.Add(number);
            return number;
        }

        private CheckBox MakeCheck(int x, int y, int width, bool value)
        {
            CheckBox check = new CheckBox();
            check.Location = new Point(x, y);
            check.Size = new Size(width, 25);
            check.Checked = value;
            check.ForeColor = Color.White;
            check.BackColor = Color.Transparent;
            Controls.Add(check);
            return check;
        }

        private Button MakeButton(string text, int x, int y, int width, Color color)
        {
            Button button = new Button();
            button.Text = text;
            button.Location = new Point(x, y);
            button.Size = new Size(width, 38);
            button.FlatStyle = FlatStyle.Flat;
            button.FlatAppearance.BorderColor = color;
            button.FlatAppearance.BorderSize = 1;
            button.BackColor = panel;
            button.ForeColor = color;
            button.Cursor = Cursors.Hand;
            Controls.Add(button);
            return button;
        }

        private void UpdateCharacterLock()
        {
            if (characterLock == null) return;
            unlockAll.Enabled=bannedCharacters.Count>0;
            unlockAll.Text=L("DESBLOQUEAR TODOS","UNLOCK ALL","DESBLOQUEAR TODOS")+"  ("+bannedCharacters.Count+")";
            characterLock.Enabled = selectedCharacter.Length > 0 && !selectedCharacter.Equals("goku", StringComparison.OrdinalIgnoreCase);
            characterLock.Text = bannedCharacters.Contains(selectedCharacter)
                ? (L("DESBLOQUEAR", "UNLOCK", "DESBLOQUEAR")) : (L("BLOQUEAR", "LOCK", "BLOQUEAR"));
            characterLock.BackColor = bannedCharacters.Contains(selectedCharacter) ? Color.DarkRed : panel;
            characterName.Text = selectedCharacter + (bannedCharacters.Contains(selectedCharacter) ? "  [X]" : "");
            foreach (Control control in characterStrip.Controls) {
                Button button = control as Button;
                if (button != null) button.FlatAppearance.BorderColor = bannedCharacters.Contains(Convert.ToString(button.Tag)) ? Color.OrangeRed : cyan;
            }
        }
        private void BuildCharacterTab()
        {
            charactersTab = new TabPage("PERSONAJES"); charactersTab.BackColor = background;
            mainTabs.TabPages.Add(charactersTab);
            characterHelp = new Label(); characterHelp.Dock = DockStyle.Top; characterHelp.Height = 56;
            characterHelp.ForeColor = Color.White; charactersTab.Controls.Add(characterHelp);
            characterStrip = new FlowLayoutPanel(); characterStrip.Dock = DockStyle.Bottom;
            characterStrip.Height = 154; characterStrip.WrapContents = false; characterStrip.AutoScroll = true;
            charactersTab.Controls.Add(characterStrip);
            characterPreview = new PictureBox(); characterPreview.Location = new Point(340, 75);
            characterPreview.Size = new Size(280, 280); characterPreview.SizeMode = PictureBoxSizeMode.Zoom;
            charactersTab.Controls.Add(characterPreview);
            characterName = new Label(); characterName.Location = new Point(340, 360); characterName.Size = new Size(400, 32);
            characterName.ForeColor = Color.White; charactersTab.Controls.Add(characterName);
            characterLock = new Button(); characterLock.Location = new Point(650, 190); characterLock.Size = new Size(180, 52);
            characterLock.ForeColor = cyan; charactersTab.Controls.Add(characterLock);
            characterLock.Paint += delegate(object sender, PaintEventArgs e) {
                using (Pen pen = new Pen(cyan, 2)) { e.Graphics.DrawRectangle(pen, 10, 12, 12, 12); e.Graphics.DrawRectangle(pen, 6, 22, 20, 17); }
            };
            unlockAll = MakeButton("",0,0,235,orange);
            MoveTo(charactersTab,unlockAll);
            unlockAll.Click += delegate {
                bannedCharacters.Clear();
                characterBansDirty=true;
                UpdateCharacterLock();
            };
            characterLock.FlatStyle=FlatStyle.Flat;
            characterLock.Padding=new Padding(26,0,0,0);
            characterLock.Click += delegate {
                if (!characterLock.Enabled) return;
                if (!bannedCharacters.Remove(selectedCharacter)) {
                    bannedCharacters.Add(selectedCharacter);
                    if (Encoding.UTF8.GetByteCount(String.Join(",", bannedCharacters.ToArray())) > 255) {
                        bannedCharacters.Remove(selectedCharacter);
                        MessageBox.Show(L("La lista está llena. Desbloquea otro personaje primero.", "The list is full. Unlock another character first.", "A lista está cheia. Desbloqueie outro personagem primeiro."));
                    }
                }
                characterBansDirty = true;
                UpdateCharacterLock();
            };
            string players = Path.Combine(root, "ZEQ2", "players");
            if (Directory.Exists(players)) foreach (string directory in Directory.GetDirectories(players).OrderBy(delegate(string d) { return d; })) {
                if (!File.Exists(Path.Combine(directory, "animation.cfg"))) continue;
                string model = Path.GetFileName(directory);
                Button portrait = new Button(); portrait.Tag = model; portrait.Size = new Size(112, 112);
                portrait.FlatStyle = FlatStyle.Flat; portrait.ForeColor = Color.White; portrait.BackColor = panel;
                portrait.Text = model; portrait.TextAlign = ContentAlignment.BottomCenter;
                string icon = Path.Combine(directory, "tier1", "icon.png");
                try { if (File.Exists(icon)) using (MemoryStream stream = new MemoryStream(File.ReadAllBytes(icon))) using (Image image = Image.FromStream(stream)) {
                    portrait.BackgroundImage = new Bitmap(image); portrait.BackgroundImageLayout = ImageLayout.Zoom;
                } } catch { }
                portrait.Click += delegate(object sender, EventArgs args) {
                    Button chosen = (Button)sender; selectedCharacter = Convert.ToString(chosen.Tag);
                    characterPreview.Image = chosen.BackgroundImage; UpdateCharacterLock();
                };
                characterStrip.Controls.Add(portrait);
            }
            if(characterStrip.Controls.Count>0){
                Button first=(Button)characterStrip.Controls[0];
                selectedCharacter=Convert.ToString(first.Tag);
                characterPreview.Image=first.BackgroundImage;
                UpdateCharacterLock();
            }
            charactersTab.Leave += delegate {
                if (!characterBansDirty) return;
                try { SaveConfiguration(true); characterBansDirty = false; }
                catch (Exception ex) { MessageBox.Show(ex.Message, "ZEQ2 Ascendant"); }
            };
            FormClosing += delegate(object sender, FormClosingEventArgs e) {
                if (!characterBansDirty) return;
                try { SaveConfiguration(true); characterBansDirty = false; }
                catch (Exception ex) { e.Cancel = true; MessageBox.Show(ex.Message, "ZEQ2 Ascendant"); }
            };
        }

        private void BuildUi()
        {
            TableLayoutPanel shell = new TableLayoutPanel();
            shell.Dock = DockStyle.Fill;
            shell.Margin = new Padding(0);
            shell.Padding = new Padding(0);
            shell.ColumnCount = 1;
            shell.RowCount = 3;
            shell.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100f));
            shell.RowStyles.Add(new RowStyle(SizeType.Absolute, 86f));
            shell.RowStyles.Add(new RowStyle(SizeType.Percent, 100f));
            shell.RowStyles.Add(new RowStyle(SizeType.Absolute,62f));
            Controls.Add(shell);

            Panel header = new Panel();
            header.Dock = DockStyle.Fill;
            header.Margin = new Padding(0);
            header.BackColor = Color.FromArgb(11, 24, 45);
            shell.Controls.Add(header, 0, 0);

            PictureBox logo = new PictureBox();
            logo.Location = new Point(22, 15);
            logo.Size = new Size(54, 54);
            logo.SizeMode = PictureBoxSizeMode.Zoom;
            try { logo.Image = Icon.ToBitmap(); } catch { }
            header.Controls.Add(logo);

            title = new Label();
            title.Text = "ASCENDANT SERVER CREATOR";
            title.Location = new Point(88, 15);
            title.Size = new Size(560, 31);
            title.Font = new Font("Segoe UI", 15f, FontStyle.Bold);
            title.ForeColor = cyan;
            header.Controls.Add(title);

            subtitle = new Label();
            subtitle.Location = new Point(91, 49);
            subtitle.Size = new Size(560, 24);
            subtitle.ForeColor = Color.FromArgb(180, 199, 221);
            header.Controls.Add(subtitle);

            language = new ComboBox();
            language.Location = new Point(1172, 29);
            language.Size = new Size(140, 28);
            language.BackColor=panel;language.ForeColor=Color.White;language.FlatStyle=FlatStyle.Flat;
            language.DropDownStyle = ComboBoxStyle.DropDownList;
            language.Items.AddRange(new object[] { "Español", "English", "Português" });
            language.SelectedIndex = CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "pt" ? 2 : CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "en" ? 1 : 0;
            language.SelectedIndexChanged += delegate { ApplyLanguage(); };
            header.Controls.Add(language);
            language.Anchor = AnchorStyles.Top | AnchorStyles.Right;

            mainTabs = new TabControl();
            mainTabs.Dock = DockStyle.Fill;
            mainTabs.Margin = new Padding(0);
            mainTabs.Padding = new Point(18, 7);
            mainTabs.Font = new Font("Segoe UI", 10f, FontStyle.Regular);
            shell.Controls.Add(mainTabs, 0, 1);

            serverTab = new TabPage();
            serverTab.BackColor = background;
            serverTab.ForeColor = Color.White;
            serverTab.AutoScroll = true;
            serverTab.AutoScrollMinSize = Size.Empty;
            serverTab.Enter += delegate { BeginInvoke(new MethodInvoker(ResetServerScroll)); };
            mainTabs.TabPages.Add(serverTab);

            mapRotationTab = new TabPage();
            mapRotationTab.BackColor = background;
            mapRotationTab.ForeColor = Color.White;
            mapRotationTab.AutoScroll = true;
            mapRotationTab.AutoScrollMinSize = Size.Empty;
            mainTabs.TabPages.Add(mapRotationTab);

            tournamentTab = new TabPage();
            tournamentTab.BackColor = background;
            tournamentTab.ForeColor = Color.White;
            tournamentTab.AutoScroll = true;
            tournamentTab.AutoScrollMinSize = Size.Empty;
            mainTabs.TabPages.Add(tournamentTab);
            BuildCharacterTab();

            tournamentTitle = new Label();
            tournamentTitle.Location = new Point(28, 24);
            tournamentTitle.Size = new Size(820, 34);
            tournamentTitle.Font = new Font("Segoe UI", 17f, FontStyle.Bold);
            tournamentTitle.ForeColor = cyan;
            tournamentTab.Controls.Add(tournamentTitle);

            manualTournament = MakeCheck(31, 73, 700, false);
            MoveTo(tournamentTab, manualTournament);
            tournamentHelp = new Label();
            tournamentHelp.Location = new Point(31, 112);
            tournamentHelp.Size = new Size(820, 54);
            tournamentHelp.ForeColor = Color.FromArgb(180, 199, 221);
            tournamentTab.Controls.Add(tournamentHelp);

            tournamentSeedNames = new TextBox();
            tournamentSeedNames.Location = new Point(31, 178);
            tournamentSeedNames.Size = new Size(430, 360);
            tournamentSeedNames.Multiline = true;
            tournamentSeedNames.ScrollBars = ScrollBars.Vertical;
            tournamentSeedNames.AcceptsReturn = true;
            tournamentSeedNames.AcceptsTab = false;
            tournamentSeedNames.BackColor = Color.FromArgb(27, 43, 70);
            tournamentSeedNames.ForeColor = Color.White;
            tournamentSeedNames.BorderStyle = BorderStyle.FixedSingle;
            tournamentTab.Controls.Add(tournamentSeedNames);

            Panel leftPanel = new Panel();
            leftPanel.Location = new Point(18, 15);
            leftPanel.Size = new Size(424, 540);
            leftPanel.BackColor = panel;
            serverTab.Controls.Add(leftPanel);

            Panel rightPanel = new Panel();
            rightPanel.Location = new Point(458, 15);
            rightPanel.Size = new Size(424, 540);
            rightPanel.BackColor = panel;
            serverTab.Controls.Add(rightPanel);

            Panel automationPanel = new Panel();
            automationPanel.Location = new Point(898, 15);
            automationPanel.Size = new Size(424, 540);
            automationPanel.BackColor = panel;
            serverTab.Controls.Add(automationPanel);

            // Controls are placed on the form, then moved into their panels.
            lMode = MakeLabel("Modo", 20, 20, 150); mode = MakeCombo(170, 17, 225);
            mode.Items.AddRange(new object[] { "Struggle", "Team Rounds", "Battle Royale", "Battle Royale (Duos)", "Team Duel (Shared Lives)", "Tournament (1v1)" });
            mode.FormattingEnabled = true;
            mode.Format += delegate(object sender, ListControlConvertEventArgs e) {
                string value = Convert.ToString(e.ListItem);
                switch (value) {
                    case "Team Rounds": e.Value = L("Rondas por equipos", value, "Rodadas por equipes"); break;
                    case "Battle Royale (Duos)": e.Value = L("Battle Royale (Dúos)", value, "Battle Royale (Duplas)"); break;
                    case "Team Duel (Shared Lives)": e.Value = L("Duelo por equipos (vidas compartidas)", value, "Duelo por equipes (vidas compartilhadas)"); break;
                    case "Tournament (1v1)": e.Value = L("Torneo (1v1)", value, "Torneio (1v1)"); break;
                }
            };
            mode.DropDownWidth = 390;
            mode.SelectedIndex = 0;
            lMap = MakeLabel("Mapa", 20, 60, 150); map = MakeCombo(170, 57, 182);
            refreshMaps = MakeButton("↻", 358, 55, 37, cyan); refreshMaps.Height = 29;
            refreshMaps.Click += delegate { LoadMaps(); };
            lHostname = MakeLabel("Nombre público", 20, 100, 150); hostname = MakeTextBox(170, 97, 225, false);
            hostname.Text = "Ascendant Server";
            lMotd = MakeLabel("Mensaje (MOTD)", 20, 140, 150); motd = MakeTextBox(170, 137, 225, false);
            motd.Multiline = true; motd.Height = 74; motd.Text = "Welcome to ZEQ2 Ascendant!";
            lMaxPlayers = MakeLabel("Máx. jugadores", 20, 228, 150); maxPlayers = MakeNumber(170, 225, 95, 2, MaxServerPlayers, 16);
            lPort = MakeLabel("Puerto", 20, 268, 150); port = MakeNumber(170, 265, 110, 1024, 65535, 27960);
            lPassword = MakeLabel("Contraseña", 20, 308, 150); password = MakeTextBox(170, 305, 225, true);
            lRcon = MakeLabel("Clave RCON", 20, 348, 150); rcon = MakeTextBox(170, 345, 225, true);
            publicServer = MakeCheck(20, 397, 180, true);
            pure = MakeCheck(215, 397, 180, false);
            allowVote = MakeCheck(20, 432, 190, false);
            friendlyFire = MakeCheck(215, 432, 180, false);

            weatherLabel = MakeLabel("",20,464,150);
            weather = MakeCombo(170,461,225);
            weather.Items.AddRange(new object[]{"0","1","2"});
            weather.SelectedIndex=0;
            struggleOrders = MakeCheck(20, 511, 388, false);
            voiceChat = MakeCheck(20,488,388,false);
            MoveTo(leftPanel, voiceChat, struggleOrders, weatherLabel, weather, lMode, mode, lMap, map, refreshMaps, lHostname, hostname,
                lMotd, motd, lMaxPlayers, maxPlayers, lPort, port, lPassword, password,
                lRcon, rcon, publicServer, pure, allowVote, friendlyFire);

            lKo = MakeLabel("Límite de KO", 20, 20, 180); koLimit = MakeNumber(235, 17, 135, 0, 999, 0);
            lTime = MakeLabel("Tiempo (minutos)", 20, 60, 180); timeLimit = MakeNumber(235, 57, 135, 0, 999, 0);
            lPower = MakeLabel("Nivel de poder inicial", 20, 100, 200); powerLevel = MakeNumber(235, 97, 135, 1, 32767, 32767);
            lPowerMax = MakeLabel("Nivel de poder máximo", 20, 140, 200); powerMaximum = MakeNumber(235, 137, 135, 1, 32767, 32767);
            lRoundLimit = MakeLabel("Límite de rondas", 20, 194, 200); roundLimit = MakeNumber(235, 191, 135, 1, 99, 7);
            lRoundTime = MakeLabel("Duración de ronda (seg.)", 20, 234, 210); roundTime = MakeNumber(235, 231, 135, 30, 3600, 600);
            lTournamentEntrants = MakeLabel("Participantes (4 u 8)", 20, 194, 210);
            tournamentEntrants = MakeNumber(235, 191, 135, 8, 16, 8);
            tournamentEntrants.Increment = 8;
            tournamentEntrants.ReadOnly = true;
            lTournamentSeconds = MakeLabel("Duración de duelo (seg.)", 20, 234, 210);
            tournamentSeconds = MakeNumber(235, 231, 135, 180, 600, 180);
            tournamentEntrants.ValueChanged += delegate { UpdateModeFields(); };
            lStartDelay = MakeLabel("Espera inicial (seg.)", 20, 274, 200); startDelay = MakeNumber(235, 271, 135, 0, 300, 15);
            lRestDelay = MakeLabel("Descanso final (seg.)", 20, 314, 200); restDelay = MakeNumber(235, 311, 135, 0, 300, 40);

            Label note = MakeLabel("", 20, 367, 374);
            note.Name = "note";
            note.Height = 74;
            note.ForeColor = Color.FromArgb(157, 178, 201);
			lStruggleRotationMinutes = MakeLabel("Struggle en rotación (min.)", 20, 455, 210);
			struggleRotationMinutes = MakeNumber(235, 452, 135, 1, 999, 20);
			lTeamLives = MakeLabel("Vidas compartidas/equipo", 20, 495, 210);
			teamLives = MakeNumber(235, 492, 135, 1, 99, 12);

            MoveTo(rightPanel, lKo, koLimit, lTime, timeLimit, lPower, powerLevel,
                lPowerMax, powerMaximum, lRoundLimit, roundLimit, lRoundTime, roundTime,
                lTournamentEntrants, tournamentEntrants, lTournamentSeconds, tournamentSeconds,
                lStartDelay, startDelay, lRestDelay, restDelay, note,
                lStruggleRotationMinutes, struggleRotationMinutes,
                lTeamLives, teamLives);

            rotationEnabled = MakeCheck(20, 16, 360, true);
            lRotationRounds = MakeLabel("Rondas antes de cambiar", 20, 48, 360);
            rotateStruggle = MakeCheck(20, 78, 220, true);
            rotationStruggleRounds = MakeNumber(300, 76, 92, 1, 99, 5);
            rotateTeamRounds = MakeCheck(20, 113, 130, true);
            rotateTeamDuel = MakeCheck(155, 113, 140, false);
            rotationTeamRounds = MakeNumber(300, 111, 92, 1, 99, 7);
            rotateBRSolo = MakeCheck(20, 148, 220, true);
            rotationBRSoloRounds = MakeNumber(300, 146, 92, 1, 99, 5);
            rotateBRDuos = MakeCheck(20, 183, 220, true);
            rotationBRDuosRounds = MakeNumber(300, 181, 92, 1, 99, 5);

            randomMaps = MakeCheck(20, 225, 360, false);
            lRandomInterval = MakeLabel("Cada N rondas (0 = al cambiar modo)", 20, 258, 275);
            randomMapInterval = MakeNumber(300, 255, 92, 0, 99, 0);

            autoFill = MakeCheck(20, 300, 360, true);
            lAutoFillTarget = MakeLabel("Objetivo de jugadores", 20, 334, 230);
            autoFillTarget = MakeNumber(300, 331, 92, 2, MaxServerPlayers, 16);
            lDifficulty = MakeLabel("Dificultad de bots", 20, 369, 230);
            botDifficulty = MakeCombo(250, 366, 142);
            botDifficulty.Items.AddRange(new object[] { "easy", "normal", "hard", "elite", "random" });
            botDifficulty.FormattingEnabled = true;
            botDifficulty.Format += delegate(object sender, ListControlConvertEventArgs e) {
                string value = Convert.ToString(e.ListItem);
                switch (value) {
                    case "easy": e.Value = L("Fácil", "Easy", "Fácil"); break;
                    case "normal": e.Value = "Normal"; break;
                    case "hard": e.Value = L("Difícil", "Hard", "Difícil"); break;
                    case "elite": e.Value = "Elite"; break;
                    case "random": e.Value = L("Aleatoria", "Random", "Aleatória"); break;
                }
            };
            botDifficulty.SelectedIndex = 1;

            lBRMinutes = MakeLabel("Battle Royale (minutos)", 20, 414, 230);
            battleRoyaleMinutes = MakeNumber(300, 411, 92, 1, 120, 16);
            lBRLobby = MakeLabel("Cuenta inicial BR (seg.)", 20, 449, 230);
            battleRoyaleLobbyDelay = MakeNumber(300, 446, 92, 3, 60, 15);

            Label automationNote = MakeLabel("", 20, 483, 374);
            automationNote.Name = "automationNote";
            automationNote.Height = 48;
            automationNote.ForeColor = Color.FromArgb(157, 178, 201);

            MoveTo(automationPanel, rotationEnabled, lRotationRounds,
                rotateStruggle, rotationStruggleRounds, rotateTeamRounds,
                rotateTeamDuel,
                rotationTeamRounds, rotateBRSolo, rotationBRSoloRounds,
                rotateBRDuos, rotationBRDuosRounds, randomMaps,
                lRandomInterval, randomMapInterval, autoFill, lAutoFillTarget,
                autoFillTarget, lDifficulty, botDifficulty, lBRMinutes,
                battleRoyaleMinutes, lBRLobby, battleRoyaleLobbyDelay,
                automationNote);

            lLiveCommand = MakeLabel("Comando del servidor", 18, 565, 220);
            liveCommand = MakeTextBox(18, 588, 710, false);
            liveCommand.Text = "asc_server_status";
            sendCommand = MakeButton("ENVIAR COMANDO", 742, 582, 174, cyan);
            restartServer = MakeButton("REINICIAR EN 10 SEG.", 930, 582, 250, orange);
            sendCommand.Click += delegate { SendLiveCommand(); };
            restartServer.Click += delegate { RestartLiveServer(); };

            save = MakeButton("Guardar configuración", 894, 659, 200, cyan);
            start = MakeButton("INICIAR SERVIDOR", 1110, 659, 208, orange);
            save.Click += delegate {
                try { SaveConfiguration(false); }
                catch (Exception ex) { MessageBox.Show(ex.Message, "ZEQ2 Ascendant", MessageBoxButtons.OK, MessageBoxIcon.Error); }
            };
            start.Click += delegate { StartServer(); };
            status = MakeLabel("", 18, 638, 850);
            status.ForeColor = Color.FromArgb(152, 219, 170);
            MoveTo(serverTab, lLiveCommand, liveCommand, sendCommand, restartServer,
                save, start, status);

            rotationMapTitle = new Label();
            rotationMapTitle.Location = new Point(28, 24);
            rotationMapTitle.Size = new Size(820, 34);
            rotationMapTitle.Font = new Font("Segoe UI", 17f, FontStyle.Bold);
            rotationMapTitle.ForeColor = cyan;
            mapRotationTab.Controls.Add(rotationMapTitle);

            rotationMapHelp = new Label();
            rotationMapHelp.Location = new Point(31, 67);
            rotationMapHelp.Size = new Size(820, 48);
            rotationMapHelp.Font = new Font("Segoe UI", 10f, FontStyle.Regular);
            rotationMapHelp.ForeColor = Color.FromArgb(180, 199, 221);
            mapRotationTab.Controls.Add(rotationMapHelp);

            selectAllMaps = MakeButton("SELECCIONAR TODOS", 31, 124, 210, cyan);
            clearMaps = MakeButton("LIMPIAR SELECCIÓN", 255, 124, 210, orange);
            MoveTo(mapRotationTab, selectAllMaps, clearMaps);
            selectAllMaps.Click += delegate
            {
                for (int i = 0; i < rotationMaps.Items.Count; i++)
                    rotationMaps.SetItemChecked(i, true);
            };
            clearMaps.Click += delegate
            {
                for (int i = 0; i < rotationMaps.Items.Count; i++)
                    rotationMaps.SetItemChecked(i, false);
            };

            rotationMaps = new CheckedListBox();
            rotationMaps.Location = new Point(31, 176);
            rotationMaps.Size = new Size(820, 385);
            rotationMaps.Anchor = AnchorStyles.Top | AnchorStyles.Left;
            rotationMaps.CheckOnClick = true;
            rotationMaps.MultiColumn = true;
            rotationMaps.ColumnWidth = 260;
            rotationMaps.HorizontalScrollbar = true;
            rotationMaps.BackColor = Color.FromArgb(18, 31, 54);
            rotationMaps.ForeColor = Color.White;
            rotationMaps.BorderStyle = BorderStyle.FixedSingle;
            rotationMaps.Font = new Font("Segoe UI", 10f, FontStyle.Regular);
            mapRotationTab.Controls.Add(rotationMaps);
            footer=new Panel {Dock=DockStyle.Fill,Margin=Padding.Empty,BackColor=header.BackColor};
            shell.Controls.Add(footer,0,2);
            footer.Controls.AddRange(new Control[]{status,save,start});
            cards=new Panel[]{leftPanel,rightPanel,automationPanel};
            foreach(Panel card in cards){
                foreach(Control child in card.Controls) initial[child]=child.Bounds;
                int index=Array.IndexOf(cards,card);
                heads[index]=new Label {ForeColor=cyan,BackColor=Color.FromArgb(17,42,69),TextAlign=ContentAlignment.MiddleLeft,Padding=new Padding(14,0,0,0),Font=new Font("Segoe UI",10,FontStyle.Bold)};
                card.Controls.Add(heads[index]);
            }
            mainTabs.DrawMode=TabDrawMode.OwnerDrawFixed;
            mainTabs.DrawItem+=delegate(object o,DrawItemEventArgs e){
                bool active=e.Index==mainTabs.SelectedIndex;
                using(var brush=new SolidBrush(active?Color.FromArgb(15,57,94):panel))
                    e.Graphics.FillRectangle(brush,e.Bounds);
                TextRenderer.DrawText(e.Graphics,mainTabs.TabPages[e.Index].Text,e.Font,e.Bounds,active?Color.White:cyan,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter);
                if(active)using(var pen=new Pen(orange,3))e.Graphics.DrawLine(pen,e.Bounds.Left,e.Bounds.Bottom-2,e.Bounds.Right,e.Bounds.Bottom-2);
            };
            mainTabs.Padding=new Point(11,7);
            mainTabs.SelectedIndexChanged+=delegate { Arrange(); };
            mainTabs.SizeChanged+=delegate { Arrange(); };
            footer.SizeChanged+=delegate { Arrange(); };
            Shown+=delegate { Arrange(); };
            mode.SelectedIndexChanged += delegate { UpdateModeFields(); };
            UpdateModeFields();
        }

        private CheckBox struggleOrders, voiceChat;
        private Label weatherLabel;
        private ComboBox weather;
        private Button unlockAll;
        private Panel footer;
        private Panel[] cards;
        private Label[] heads=new Label[3];
        private Dictionary<Control,Rectangle> initial=new Dictionary<Control,Rectangle>();
        private bool arranging;
        private void Arrange(){
            if(cards==null || arranging || WindowState==FormWindowState.Minimized)return;
            arranging=true;
            try{
                mainTabs.SizeMode=TabSizeMode.Fixed;
                mainTabs.ItemSize=new Size(Math.Max(140,(mainTabs.Width-6)/4),34);
                int w=mainTabs.DisplayRectangle.Width,h=mainTabs.DisplayRectangle.Height;
                int fw=footer.Width;
                // Windows may report a negative tab client area during minimize/restore.
                // Wait for the next SizeChanged before positioning the command row.
                if(w<=496 || h<=0 || fw<=496)return;
                save.SetBounds(fw-467,11,231,39);
                start.SetBounds(fw-224,11,208,39);
                status.SetBounds(16,7,Math.Max(100,fw-496),48);
                status.AutoEllipsis=true;
                status.TextAlign=ContentAlignment.MiddleLeft;
                language.Left=language.Parent.Width-160;
                title.Width=subtitle.Width=Math.Max(250,language.Left-100);
                title.AutoEllipsis=subtitle.AutoEllipsis=true;
                int cols=w>=1260?3:w>=856?2:1;
                int gap=12,cw=(w-20-(cols+1)*gap)/cols;
                float factor=Math.Min(1.10f,Math.Max(.84f,(h-72)/545f));
                int ch=38+(int)(545*factor);
                serverTab.SuspendLayout();
                serverTab.AutoScrollPosition=Point.Empty;
                for(int i=0;i<3;i++){
                    Panel card=cards[i];
                    int width=cols==2 && i==2?cw*2+gap:cw;
                    card.SetBounds(gap+(i%cols)*(cw+gap),gap+(i/cols)*(ch+gap),width,ch);
                    heads[i].SetBounds(0,0,width,36);
                    foreach(Control c in card.Controls){
                        if(!initial.ContainsKey(c))continue;
                        Rectangle r=initial[c];
                        int x=r.X*width/424;
                        int right=r.Right*width/424;
                        if(c==refreshMaps){x=width-64;right=width-24;}
                        if(c==map)right=width-72;
                        if(c is Label && r.X==20 && r.Width<300){
                            right=(i==0?170:i==1?235:r.Y==369?250:300)*width/424-5;
                        }
                        int height=(c==motd || r.Height>42)?(int)(factor*r.Height):r.Height;
                        c.SetBounds(x,36+(int)(factor*r.Y),right-x,height);
                    }
                }
                int y=gap+((3+cols-1)/cols)*(ch+gap);
                lLiveCommand.SetBounds(16,y,w-44,23);
                liveCommand.SetBounds(16,y+31,w-496,32);
                sendCommand.SetBounds(w-468,y+27,192,38);
                restartServer.SetBounds(w-264,y+27,226,38);
                serverTab.AutoScrollMinSize=new Size(0,y+82);
                serverTab.ResumeLayout();
                rotationMapHelp.Width=tournamentHelp.Width=tournamentTitle.Width=rotationMapTitle.Width=manualTournament.Width=w-80;
                rotationMaps.SetBounds(30,177,w-75,Math.Max(136,h-201));
                int mapWidth=Math.Max(1,w-100);
                rotationMaps.ColumnWidth=mapWidth/Math.Max(1,mapWidth/225);
                tournamentSeedNames.SetBounds(30,185,w-75,Math.Max(110,h-210));
                characterHelp.Padding=new Padding(18,10,18,0);
                characterStrip.Height=154;
                int area=h-characterStrip.Height-60;
                int size=Math.Max(52,Math.Min(Math.Min(330,w/2-45),area-34));
                int middle=w/2;
                characterPreview.SetBounds(middle-size-20,58,size,size);
                characterName.SetBounds(middle-size-20,60+size,size,30);
                characterName.TextAlign=ContentAlignment.MiddleCenter;
                characterLock.SetBounds(middle+12,60+Math.Max(0,(area-103)/2),250,48);
                unlockAll.SetBounds(middle+12,characterLock.Bottom+9,250,44);
            }finally{arranging=false;}
        }

        private void UpdateModeFields()
        {
            if (tournamentEntrants == null || autoFillTarget == null) return;
            bool tournament = mode.SelectedIndex == 5;
            lRoundLimit.Visible = roundLimit.Visible = !tournament;
            lRoundTime.Visible = roundTime.Visible = !tournament;
            lTournamentEntrants.Visible = tournamentEntrants.Visible = tournament;
            lTournamentSeconds.Visible = tournamentSeconds.Visible = tournament;
            lTime.Text = tournament
                ? (L("Torneo: sin límite global", "Tournament: no global limit", "Torneio: sem limite global"))
                : (L("Tiempo (minutos)", "Time (minutes)", "Tempo (minutos)"));
            timeLimit.Enabled = !tournament;
            koLimit.Enabled = !tournament;
            rotationEnabled.Enabled = !tournament;
            rotateStruggle.Enabled = rotateTeamRounds.Enabled = rotateTeamDuel.Enabled = !tournament;
            rotateBRSolo.Enabled = rotateBRDuos.Enabled = !tournament;
            randomMaps.Enabled = randomMapInterval.Enabled = !tournament;
            int entrants = Convert.ToInt32(tournamentEntrants.Value);
            maxPlayers.Minimum = tournament ? entrants : 2;
            autoFillTarget.Minimum = tournament ? entrants : 2;
            if (tournament) autoFillTarget.Value = entrants;
        }

        private void MoveTo(Control target, params Control[] controls)
        {
            foreach (Control control in controls)
            {
                Point local = control.Location;
                Controls.Remove(control);
                target.Controls.Add(control);
                control.Location = local;
            }
        }

        private void ApplyLanguage()
        {
            if (subtitle == null) return;
            Text = L("ZEQ2 Ascendant - Creador de servidores", "ZEQ2 Ascendant - Server Creator", "ZEQ2 Ascendant - Criador de servidores");
            title.Text = L("CREADOR DE SERVIDORES ASCENDANT", "ASCENDANT SERVER CREATOR", "CRIADOR DE SERVIDORES ASCENDANT");
            ((LocalizedComboBox)mode).RefreshLabels();
            ((LocalizedComboBox)botDifficulty).RefreshLabels();
            if (serverTab != null) serverTab.Text = L("SERVIDOR", "SERVER", "SERVIDOR");
            if (mapRotationTab != null) mapRotationTab.Text = L("ROTACIÓN DE MAPAS", "MAP ROTATION", "ROTAÇÃO DE MAPAS");
            if (tournamentTab != null) tournamentTab.Text = L("TORNEO", "TOURNAMENT", "TORNEIO");
            if (tournamentTitle != null) tournamentTitle.Text = L("CONFIGURACIÓN DEL TORNEO", "TOURNAMENT SETUP", "CONFIGURAÇÃO DO TORNEIO");
            if (manualTournament != null) manualTournament.Text = L("Usar participantes y orden de bracket manuales", "Use a manually seeded participant list and bracket order", "Usar lista de participantes e ordem da chave manuais");
            if (tournamentHelp != null) tournamentHelp.Text = L("Inscripción por nombre exacto visible en el juego. Escribe un participante por línea, en orden de bracket; la primera línea juega contra la segunda. El torneo espera hasta que todos estén conectados.", "Register players by their exact in-game display name. Enter one name per line in bracket order; line 1 plays line 2. The tournament waits until every listed player is connected.", "Inscreva os jogadores pelo nome exato exibido no jogo. Digite um nome por linha na ordem da chave; a linha 1 enfrenta a linha 2. O torneio aguarda todos os participantes se conectarem.");
            if (rotationMapTitle != null) rotationMapTitle.Text = L("MAPAS DE LA ROTACIÓN", "MAP ROTATION POOL", "MAPAS DA ROTAÇÃO");
            if (rotationMapHelp != null) rotationMapHelp.Text = L("Marca los mapas que el servidor podrá elegir. Esta lista se usa cuando activas MAPAS ALEATORIOS en la pestaña Servidor.", "Check the maps the server may choose. This list is used when RANDOM MAPS is enabled on the Server tab.", "Marque os mapas que o servidor poderá escolher. Esta lista é usada quando MAPAS ALEATÓRIOS está ativado na aba Servidor.");
            if (selectAllMaps != null) selectAllMaps.Text = L("SELECCIONAR TODOS", "SELECT ALL", "SELECIONAR TODOS");
            if (clearMaps != null) clearMaps.Text = L("LIMPIAR SELECCIÓN", "CLEAR SELECTION", "LIMPAR SELEÇÃO");
            subtitle.Text = L("Configura y abre un servidor dedicado sin editar archivos.", "Configure and launch a dedicated server without editing files.", "Configure e inicie um servidor dedicado sem editar arquivos.");
            if (charactersTab != null) {
                charactersTab.Text = L("PERSONAJES", "CHARACTERS", "PERSONAGENS");
                characterHelp.Text = L("Selecciona un retrato y usa el candado. Al salir de esta pestaña se guarda. Goku es el reemplazo reservado.", "Select a portrait and use the lock. Leaving this tab saves changes. Goku is the reserved fallback.", "Selecione um retrato e use o cadeado. Ao sair desta aba, as alterações são salvas. Goku é a substituição reservada.");
                UpdateCharacterLock();
            }
            int w=Math.Max(0,weather.SelectedIndex);
            weather.Items[0]=L("Despejado","Clear","Céu limpo");
            weather.Items[1]=L("Lluvia automática","Automatic rain","Chuva automática");
            weather.Items[2]=L("Lluvia constante","Continuous rain","Chuva contínua");
            weather.SelectedIndex=w;
            voiceChat.Text=L("Voz - Proximidad, equipo y grupo","Voice - Proximity, team and group","Voz - Proximidade, equipe e grupo");
            struggleOrders.Text=L("Struggle - Reclutar bots por chat","Struggle - Recruit bots in chat","Struggle - Recrutar bots pelo chat");
            weatherLabel.Text=L("Clima","Weather","Clima");
            heads[0].Text=L("01   CONEXIÓN","01   CONNECTION","01   CONEXÃO");
            heads[1].Text=L("02   REGLAS DE PARTIDA","02   MATCH RULES","02   REGRAS DA PARTIDA");
            heads[2].Text=L("03   ROTACIÓN Y BOTS","03   ROTATION AND BOTS","03   ROTAÇÃO E BOTS");
            lMode.Text = L("Modo de juego", "Game mode", "Modo de jogo");
            lMap.Text = L("Mapa", "Map", "Mapa");
            lHostname.Text = L("Nombre público", "Public name", "Nome público");
            lMotd.Text = L("Mensaje (MOTD)", "Message (MOTD)", "Mensagem (MOTD)");
            lMaxPlayers.Text = L("Máx. jugadores", "Max players", "Máx. jogadores");
            lPort.Text = L("Puerto", "Port", "Porta");
            lPassword.Text = L("Contraseña", "Password", "Senha");
            lRcon.Text = L("Clave RCON", "RCON password", "Senha RCON");
            lKo.Text = L("Límite de KO", "KO limit", "Limite de KO");
            lTime.Text = L("Tiempo (minutos)", "Time (minutes)", "Tempo (minutos)");
            lPower.Text = L("Nivel de poder inicial", "Initial power level", "Nível de poder inicial");
            lPowerMax.Text = L("Nivel de poder máximo", "Maximum power level", "Nível de poder máximo");
            lRoundLimit.Text = L("Límite de rondas", "Round limit", "Limite de rodadas");
            lRoundTime.Text = L("Duración de ronda (seg.)", "Round duration (sec.)", "Duração da rodada (seg.)");
            lTournamentEntrants.Text = L("Participantes (8 o 16)", "Entrants (8 or 16)", "Participantes (8 ou 16)");
            lTournamentSeconds.Text = L("Duración de duelo (seg.)", "Duel duration (sec.)", "Duração do duelo (seg.)");
            lStruggleRotationMinutes.Text = L("Struggle rotación (min.)", "Struggle rotation (min.)", "Rotação Struggle (min.)");
            lTeamLives.Text = L("Vidas compartidas/equipo", "Shared lives/team", "Vidas compartilhadas/equipe");
            lStartDelay.Text = L("Espera inicial (seg.)", "Initial delay (sec.)", "Espera inicial (seg.)");
            lRestDelay.Text = L("Descanso final (seg.)", "Post-match rest (sec.)", "Descanso final (seg.)");
            publicServer.Text = L("Servidor público", "Public server", "Servidor público");
            pure.Text = L("Servidor puro", "Pure server", "Servidor puro");
            allowVote.Text = L("Permitir callvote", "Allow callvote", "Permitir callvote");
            friendlyFire.Text = L("Fuego amigo", "Friendly fire", "Fogo amigo");
            rotationEnabled.Text = L("ROTACIÓN AUTOMÁTICA DE MODOS", "AUTOMATIC MODE ROTATION", "ROTAÇÃO AUTOMÁTICA DE MODOS");
            lRotationRounds.Text = L("Rondas antes de cambiar de modo", "Rounds before changing mode", "Rodadas antes de mudar de modo");
            rotateStruggle.Text = "Struggle";
            rotateTeamRounds.Text = L("Equipos", "Team Rounds", "Equipes");
            rotateTeamDuel.Text = L("Duelo grupal", "Team Duel", "Duelo em equipe");
            rotateBRSolo.Text = L("Battle Royale (solitario)", "Battle Royale (solo)", "Battle Royale (solo)");
            rotateBRDuos.Text = L("Battle Royale (Dúos)", "Battle Royale (Duos)", "Battle Royale (Duplas)");
            randomMaps.Text = L("MAPAS ALEATORIOS", "RANDOM MAPS", "MAPAS ALEATÓRIOS");
            lRandomInterval.Text = L("Cada N rondas (0 = al cambiar modo)", "Every N rounds (0 = on mode change)", "A cada N rodadas (0 = ao mudar modo)");
            autoFill.Text = L("RELLENO AUTOMÁTICO PERMANENTE", "PERMANENT AUTOMATIC FILL", "PREENCHIMENTO AUTOMÁTICO PERMANENTE");
            lAutoFillTarget.Text = L("Objetivo de jugadores", "Player target", "Meta de jogadores");
            lDifficulty.Text = L("Dificultad de bots", "Bot difficulty", "Dificuldade dos bots");
            lBRMinutes.Text = L("Battle Royale (minutos)", "Battle Royale (minutes)", "Battle Royale (minutos)");
            lBRLobby.Text = L("Cuenta inicial BR (seg.)", "BR lobby countdown (sec.)", "Contagem inicial BR (seg.)");
            lLiveCommand.Text = L("Comando en vivo (RCON local)", "Live command (local RCON)", "Comando ao vivo (RCON local)");
            sendCommand.Text = L("ENVIAR COMANDO", "SEND COMMAND", "ENVIAR COMANDO");
            restartServer.Text = L("REINICIAR EN 10 SEG.", "RESTART IN 10 SEC.", "REINICIAR EM 10 SEG.");
            save.Text = L("GUARDAR CONFIGURACIÓN", "SAVE CONFIGURATION", "SALVAR CONFIGURAÇÃO");
            start.Text = L("INICIAR SERVIDOR", "START SERVER", "INICIAR SERVIDOR");
            Control[] notes = Controls.Find("note", true);
            if (notes.Length > 0)
                notes[0].Text = L("Hasta 60 jugadores. El modo elegido activa sus propias reglas.", "Up to 60 players. The selected mode applies its own rules.", "Até 60 jogadores. O modo selecionado aplica suas próprias regras.");
            Control[] automationNotes = Controls.Find("automationNote", true);
            if (automationNotes.Length > 0)
                automationNotes[0].Text = L("Los jugadores tienen prioridad sobre los bots.", "Players take priority over bots.", "Jogadores têm prioridade sobre bots.");
            UpdateModeFields();
        }

        private void LoadMaps()
        {
            string selected = map == null ? "" : Convert.ToString(map.SelectedItem);
            HashSet<string> checkedMaps = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            if (rotationMaps != null)
            {
                foreach (object item in rotationMaps.CheckedItems)
                    checkedMaps.Add(Convert.ToString(item));
            }
            string data = Path.Combine(root, "ZEQ2");
            string mapsFolder = Path.Combine(data, "maps");
            var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            if (Directory.Exists(mapsFolder))
                foreach (string bsp in Directory.GetFiles(mapsFolder, "*.bsp"))
                    names.Add(Path.GetFileNameWithoutExtension(bsp));
            if (Directory.Exists(data))
                foreach (string pack in Directory.GetFiles(data, "*.pk3"))
                {
                    try
                    {
                        using (var stream = File.OpenRead(pack))
                        using (var archive = new System.IO.Compression.ZipArchive(stream))
                        {
                            foreach (var entry in archive.Entries)
                            {
                                string path = entry.FullName;
                                if (!path.StartsWith("maps/", StringComparison.OrdinalIgnoreCase) ||
                                    !path.EndsWith(".bsp", StringComparison.OrdinalIgnoreCase)) continue;
                                string name = path.Substring(5, path.Length-9);
                                if (name.Length > 0 && name.All(c => Char.IsLetterOrDigit(c) ||
                                    c == '_' || c == '-' || c == ' ')) names.Add(name);
                            }
                        }
                    }
                    catch (InvalidDataException) { /* Ignore incomplete or unsupported packs. */ }
                    catch (IOException) { /* A pack may still be installing. */ }
                }
            string hiddenFile = Path.Combine(data, "ascendant_dev_maps.cfg");
            if (File.Exists(hiddenFile))
                foreach (string line in File.ReadAllLines(hiddenFile))
                    names.Remove(line.Split(new[] { "//" }, StringSplitOptions.None)[0].Trim());
            string[] maps = names.Where(n => !n.StartsWith("dev_", StringComparison.OrdinalIgnoreCase)
                    && !n.StartsWith("test_", StringComparison.OrdinalIgnoreCase))
                .OrderBy(n => n, StringComparer.OrdinalIgnoreCase).ToArray();
            map.Items.Clear();
            map.Items.AddRange(maps.Cast<object>().ToArray());
            if (rotationMaps != null)
            {
                bool firstLoad = rotationMaps.Items.Count == 0 && checkedMaps.Count == 0;
                rotationMaps.Items.Clear();
                foreach (string mapName in maps)
                    rotationMaps.Items.Add(mapName, firstLoad || checkedMaps.Contains(mapName));
            }
            int old = Array.FindIndex(maps, x => String.Equals(x, selected, StringComparison.OrdinalIgnoreCase));
            if (maps.Length > 0) map.SelectedIndex = old >= 0 ? old : 0;
            if (status != null)
                status.Text = maps.Length + L(" mapas detectados.", " maps detected.", " mapas detectados.");
        }

        private void SetRotationMaps(IEnumerable<string> selectedMaps)
        {
            if (rotationMaps == null) return;
            HashSet<string> selected = new HashSet<string>(selectedMaps,
                StringComparer.OrdinalIgnoreCase);
            for (int i = 0; i < rotationMaps.Items.Count; i++)
                rotationMaps.SetItemChecked(i, selected.Contains(Convert.ToString(rotationMaps.Items[i])));
        }

        private string[] SelectedRotationMaps()
        {
            if (rotationMaps == null) return new string[0];
            return rotationMaps.CheckedItems.Cast<object>()
                .Select(x => Clean(Convert.ToString(x)))
                .Where(x => !String.IsNullOrEmpty(x)).ToArray();
        }

        private static string[] ChunkMapList(string[] maps)
        {
            List<string> chunks = new List<string>();
            StringBuilder current = new StringBuilder();
            foreach (string mapName in maps)
            {
                if (current.Length > 0 && current.Length + mapName.Length + 1 > 220)
                {
                    chunks.Add(current.ToString());
                    current.Length = 0;
                }
                if (current.Length > 0) current.Append(' ');
                current.Append(mapName);
            }
            if (current.Length > 0) chunks.Add(current.ToString());
            while (chunks.Count < 4) chunks.Add("");
            return chunks.Take(4).ToArray();
        }

        private static string Clean(string value)
        {
            if (value == null) return "";
            return value.Replace("\"", "'").Replace("\\", "/").Replace("\r", " ").Replace("\n", " ").Trim();
        }

        private static string CleanRconToken(string value)
        {
            string cleaned = Clean(value);
            StringBuilder token = new StringBuilder(cleaned.Length);
            foreach (char character in cleaned)
            {
                token.Append(Char.IsWhiteSpace(character) || character == ';' ? '_' : character);
            }
            return token.ToString();
        }

        private static void SetNumber(NumericUpDown control, string value)
        {
            decimal parsed;
            if (control == null || !Decimal.TryParse(value, NumberStyles.Integer,
                CultureInfo.InvariantCulture, out parsed)) return;
            if (parsed < control.Minimum) parsed = control.Minimum;
            if (parsed > control.Maximum) parsed = control.Maximum;
            control.Value = parsed;
        }

        private static bool SavedBool(Dictionary<string, string> values,
            string key, bool fallback)
        {
            string value;
            if (!values.TryGetValue(key, out value)) return fallback;
            return value == "1" || value.Equals("true", StringComparison.OrdinalIgnoreCase);
        }

        private static void SelectText(ComboBox control, string value)
        {
            if (control == null || String.IsNullOrEmpty(value)) return;
            for (int index = 0; index < control.Items.Count; index++)
            {
                if (String.Equals(Convert.ToString(control.Items[index]), value,
                    StringComparison.OrdinalIgnoreCase))
                {
                    control.SelectedIndex = index;
                    return;
                }
            }
        }

        private void LoadSavedConfiguration()
        {
            string path = Path.Combine(root, "ZEQ2", "ascendant_server_creator.cfg");
            if (!File.Exists(path)) return;

            try
            {
                Dictionary<string, string> values = new Dictionary<string, string>(
                    StringComparer.OrdinalIgnoreCase);
                foreach (string rawLine in File.ReadAllLines(path))
                {
                    string line = rawLine.Trim();
                    if (line.Length == 0 || line.StartsWith("//")) continue;
                    if (line.StartsWith("seta ", StringComparison.OrdinalIgnoreCase))
                        line = line.Substring(5).TrimStart();
                    else if (line.StartsWith("set ", StringComparison.OrdinalIgnoreCase))
                        line = line.Substring(4).TrimStart();
                    else continue;

                    int separator = line.IndexOf(' ');
                    if (separator <= 0) continue;
                    string key = line.Substring(0, separator).Trim();
                    string savedValue = line.Substring(separator + 1).Trim();
                    if (savedValue.Length >= 2 && savedValue[0] == '"'
                        && savedValue[savedValue.Length - 1] == '"')
                        savedValue = savedValue.Substring(1, savedValue.Length - 2);
                    values[key] = savedValue;
                }

                string textValue;
                int languageIndex;
                if (values.TryGetValue("asc_creatorLanguage", out textValue)
                    && Int32.TryParse(textValue, out languageIndex))
                    language.SelectedIndex = Math.Max(0, Math.Min(2, languageIndex));
                if (values.TryGetValue("sv_hostname", out textValue) && textValue != "ZEQ2 Ascendant Server" && textValue != "ZEQ2-Lite Server") hostname.Text = textValue;
                int weatherIndex;
                if (values.TryGetValue("g_ascWeather",out textValue) && int.TryParse(textValue,out weatherIndex))
                    weather.SelectedIndex = Math.Max(0, Math.Min(2, weatherIndex));
                if (values.TryGetValue("g_motd", out textValue)) motd.Text = textValue;
                if (values.TryGetValue("g_password", out textValue)) password.Text = textValue;
                if (values.TryGetValue("g_ascendantBannedCharacters", out textValue)) {
                    bannedCharacters = new HashSet<string>(textValue.Split(new char[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries), StringComparer.OrdinalIgnoreCase);
                    bannedCharacters.Remove("goku");
                    UpdateCharacterLock();
                }
                if (values.TryGetValue("rconPassword", out textValue)) rcon.Text = textValue;
                if (values.TryGetValue("asc_creatorMap", out textValue)) SelectText(map, textValue);

                if (values.TryGetValue("sv_maxclients", out textValue)) SetNumber(maxPlayers, textValue);
                if (values.TryGetValue("net_port", out textValue)) SetNumber(port, textValue);
                if (values.TryGetValue("fraglimit", out textValue)) SetNumber(koLimit, textValue);
                if (values.TryGetValue("timelimit", out textValue)) SetNumber(timeLimit, textValue);
                if (values.TryGetValue("g_powerlevel", out textValue)) SetNumber(powerLevel, textValue);
                if (values.TryGetValue("g_powerlevelMaximum", out textValue)) SetNumber(powerMaximum, textValue);
                if (values.TryGetValue("g_ascendantRoundLimit", out textValue)) SetNumber(roundLimit, textValue);
                if (values.TryGetValue("g_ascendantRoundTime", out textValue)) SetNumber(roundTime, textValue);
                if (values.TryGetValue("g_ascendantRoundDelay", out textValue)) SetNumber(startDelay, textValue);
                if (values.TryGetValue("g_ascendantMatchDelay", out textValue)) SetNumber(restDelay, textValue);
                if (values.TryGetValue("g_ascendantStruggleTime", out textValue)) SetNumber(struggleRotationMinutes, textValue);
                if (values.TryGetValue("g_ascendantTeamLives", out textValue)) SetNumber(teamLives, textValue);
                if (values.TryGetValue("g_ascendantTournamentSize", out textValue)) SetNumber(tournamentEntrants, textValue);
                if (values.TryGetValue("g_ascendantTournamentTime", out textValue)) SetNumber(tournamentSeconds, textValue);
                manualTournament.Checked = SavedBool(values, "g_ascendantTournamentManual", false);
                List<string> tournamentSeeds = new List<string>();
                for (int seed = 1; seed <= 16; seed++)
                {
                    if (values.TryGetValue("g_ascendantTournamentSeed" + seed, out textValue))
                        tournamentSeeds.Add(textValue);
                    else tournamentSeeds.Add("");
                }
                tournamentSeedNames.Lines = tournamentSeeds.ToArray();
                if (values.TryGetValue("g_ascendantRotationStruggleRounds", out textValue)) SetNumber(rotationStruggleRounds, textValue);
                if (values.TryGetValue("g_ascendantRotationTeamRounds", out textValue)) SetNumber(rotationTeamRounds, textValue);
                if (values.TryGetValue("g_ascendantRotationBRSoloRounds", out textValue)) SetNumber(rotationBRSoloRounds, textValue);
                if (values.TryGetValue("g_ascendantRotationBRDuosRounds", out textValue)) SetNumber(rotationBRDuosRounds, textValue);
                if (values.TryGetValue("g_ascendantRandomMapInterval", out textValue)) SetNumber(randomMapInterval, textValue);
                if (values.TryGetValue("g_ascendantAutoFillTarget", out textValue)) SetNumber(autoFillTarget, textValue);
                if (values.TryGetValue("g_ascendantBattleRoyaleStartDelay", out textValue)) SetNumber(battleRoyaleLobbyDelay, textValue);
                if (values.TryGetValue("g_ascendantBattleRoyaleTime", out textValue))
                {
                    int seconds;
                    if (Int32.TryParse(textValue, out seconds))
                        SetNumber(battleRoyaleMinutes, Math.Max(1, seconds / 60).ToString(CultureInfo.InvariantCulture));
                }

                publicServer.Checked = SavedBool(values, "asc_creatorPublic", publicServer.Checked);
                pure.Checked = SavedBool(values, "sv_pure", pure.Checked);
                allowVote.Checked = SavedBool(values, "g_allowVote", allowVote.Checked);
                voiceChat.Checked = SavedBool(values, "sv_ascVoice", false);
                struggleOrders.Checked = SavedBool(values, "g_struggleOrders", false);
                friendlyFire.Checked = SavedBool(values, "g_friendlyFire", friendlyFire.Checked);
                rotationEnabled.Checked = SavedBool(values, "g_ascendantModeRotation", rotationEnabled.Checked);
                randomMaps.Checked = SavedBool(values, "g_ascendantRandomMaps", randomMaps.Checked);
                autoFill.Checked = SavedBool(values, "g_ascendantAutoFill", autoFill.Checked);
                if (values.TryGetValue("g_ascendantBotDifficulty", out textValue)) SelectText(botDifficulty, textValue);

                List<string> savedMaps = new List<string>();
                for (int chunk = 1; chunk <= 4; chunk++)
                {
                    string key = chunk == 1 ? "g_ascendantRotationMaps"
                        : "g_ascendantRotationMaps" + chunk;
                    if (values.TryGetValue(key, out textValue))
                        savedMaps.AddRange(textValue.Split(new char[] { ' ', ',', ';' },
                            StringSplitOptions.RemoveEmptyEntries));
                }
                if (savedMaps.Count > 0) SetRotationMaps(savedMaps);

                if (values.TryGetValue("g_ascendantRotationModes", out textValue))
                {
                    string padded = " " + textValue.ToLowerInvariant() + " ";
                    rotateStruggle.Checked = padded.Contains(" struggle ");
                    rotateTeamRounds.Checked = padded.Contains(" teamrounds ");
                    rotateTeamDuel.Checked = padded.Contains(" teamduel ");
                    rotateBRSolo.Checked = padded.Contains(" brsolo ");
                    rotateBRDuos.Checked = padded.Contains(" brduos ");
                }

                bool tournament = SavedBool(values, "g_ascendantTournament", false);
                bool royale = SavedBool(values, "g_ascendantBattleRoyale", false);
                bool duos = SavedBool(values, "g_ascendantBattleRoyaleDuos", false);
                bool rounds = SavedBool(values, "g_ascendantRounds", false);
                bool duel = SavedBool(values, "g_ascendantTeamDuel", false);
                mode.SelectedIndex = tournament ? 5 : royale ? (duos ? 3 : 2)
                    : rounds ? (duel ? 4 : 1) : 0;
                UpdateModeFields();
            }
            catch
            {
                /* A malformed old file must not prevent the creator opening. */
            }
        }

        private string SerializeCharacterBans()
        {
            string result = String.Join(",", bannedCharacters.OrderBy(delegate(string n) { return n; }).ToArray());
            if (Encoding.UTF8.GetByteCount(result) > 255)
                throw new InvalidOperationException(L(
                    "La lista de personajes bloqueados supera el límite del juego (255 bytes). Desbloquea personajes antes de guardar; no se ha recortado la lista.",
                    "The banned character list exceeds the game limit (255 bytes). Unlock characters before saving; the list has not been truncated.",
                    "A lista de personagens bloqueados excede o limite do jogo (255 bytes). Desbloqueie personagens antes de salvar; a lista não foi cortada."));
            return result;
        }

        private string BuildConfig()
        {
            string characterBans = SerializeCharacterBans();
            int modeIndex = mode.SelectedIndex < 0 ? 0 : mode.SelectedIndex;
            bool tournament = modeIndex == 5;
            int rounds = modeIndex == 1 || modeIndex == 4 ? 1 : 0;
            int royale = modeIndex == 2 || modeIndex == 3 ? 1 : 0;
            int duos = modeIndex == 3 ? 1 : 0;
            int effectiveTimeLimit = Convert.ToInt32(timeLimit.Value);
            int fillTarget = tournament ? Convert.ToInt32(tournamentEntrants.Value)
                : Math.Min(Convert.ToInt32(maxPlayers.Value), Convert.ToInt32(autoFillTarget.Value));
            string[] selectedModes = new string[]
            {
                rotateBRSolo.Checked ? "brsolo" : null,
                rotateBRDuos.Checked ? "brduos" : null,
                rotateTeamRounds.Checked ? "teamrounds" : null,
                rotateTeamDuel.Checked ? "teamduel" : null,
                rotateStruggle.Checked ? "struggle" : null
            };
            string rotationModes = String.Join(" ", selectedModes.Where(x => !String.IsNullOrEmpty(x)).ToArray());
            string[] rotationMapChunks = ChunkMapList(SelectedRotationMaps());
            if (String.IsNullOrEmpty(rotationModes))
                rotationModes = modeIndex == 0 ? "struggle" : modeIndex == 1 ? "teamrounds" : modeIndex == 2 ? "brsolo" : modeIndex == 3 ? "brduos" : "teamduel";
            StringBuilder cfg = new StringBuilder();
            cfg.AppendLine("// Generated by ZEQ2 Ascendant Server Creator");
            cfg.AppendLine("seta g_ascendantBannedCharacters \"" + characterBans + "\"");
            cfg.AppendLine("seta asc_creatorLanguage \"" + language.SelectedIndex + "\"");
            cfg.AppendLine("seta asc_creatorPublic \"" + (publicServer.Checked ? 1 : 0) + "\"");
            cfg.AppendLine("seta asc_creatorMap \"" + Clean(Convert.ToString(map.SelectedItem)) + "\"");
            cfg.AppendLine("seta sv_hostname \"" + Clean(String.IsNullOrWhiteSpace(hostname.Text) ? "Ascendant Server" : hostname.Text) + "\"");
            cfg.AppendLine("seta g_ascWeather \"" + weather.SelectedIndex + "\"");
            cfg.AppendLine("seta g_motd \"" + Clean(motd.Text) + "\"");
			cfg.AppendLine("seta sv_maxclients \"" + Math.Max(Convert.ToInt32(maxPlayers.Value), tournament ? Convert.ToInt32(tournamentEntrants.Value) : 2) + "\"");
            cfg.AppendLine("seta sv_privateClients \"0\"");
            cfg.AppendLine("seta net_port \"" + port.Value + "\"");
            cfg.AppendLine("seta g_password \"" + Clean(password.Text) + "\"");
            cfg.AppendLine("set rconPassword \"" + CleanRconToken(rcon.Text) + "\"");
            cfg.AppendLine("seta sv_pure \"" + (pure.Checked ? 1 : 0) + "\"");
            cfg.AppendLine("set g_allowVote \"" + (allowVote.Checked ? 1 : 0) + "\"");
            cfg.AppendLine("seta g_friendlyFire \"" + (friendlyFire.Checked ? 1 : 0) + "\"");
            cfg.AppendLine("seta g_struggleOrders \"" + (struggleOrders.Checked ? 1 : 0) + "\"");
            cfg.AppendLine("seta sv_ascVoice \"" + (voiceChat.Checked ? 1 : 0) + "\"");
            cfg.AppendLine("seta g_gametype \"" + (tournament ? 1 : 3) + "\"");
            cfg.AppendLine("seta g_ascendantTournament \"" + (tournament ? 1 : 0) + "\"");
            cfg.AppendLine("seta g_ascendantTournamentSize \"" + tournamentEntrants.Value + "\"");
            cfg.AppendLine("seta g_ascendantTournamentTime \"" + tournamentSeconds.Value + "\"");
            string[] tournamentSeeds = tournamentSeedNames.Lines;
            cfg.AppendLine("seta g_ascendantTournamentManual \"" + (tournament && manualTournament.Checked ? 1 : 0) + "\"");
            for (int seed = 0; seed < 16; seed++)
            {
                string seedName = seed < tournamentSeeds.Length ? Clean(tournamentSeeds[seed]) : "";
                cfg.AppendLine("seta g_ascendantTournamentSeed" + (seed + 1) + " \"" + seedName + "\"");
            }
            cfg.AppendLine("seta g_ascendantRounds \"" + rounds + "\"");
            cfg.AppendLine("seta g_ascendantTeamDuel \"" + (modeIndex == 4 ? 1 : 0) + "\"");
            cfg.AppendLine("seta g_ascendantTeamLives \"" + teamLives.Value + "\"");
            cfg.AppendLine("seta g_ascendantBattleRoyale \"" + royale + "\"");
            cfg.AppendLine("seta g_ascendantBattleRoyaleDuos \"" + duos + "\"");
            cfg.AppendLine("seta fraglimit \"" + (tournament ? 0 : koLimit.Value) + "\"");
            cfg.AppendLine("seta timelimit \"" + (tournament ? 0 : effectiveTimeLimit) + "\"");
            cfg.AppendLine("seta g_ascendantStruggleTime \"" + struggleRotationMinutes.Value + "\"");
            cfg.AppendLine("seta g_powerlevel \"" + powerLevel.Value + "\"");
            cfg.AppendLine("seta g_powerlevelMaximum \"" + powerMaximum.Value + "\"");
            cfg.AppendLine("seta g_ascendantRoundLimit \"" + roundLimit.Value + "\"");
            cfg.AppendLine("seta g_ascendantRoundTime \"" + roundTime.Value + "\"");
            cfg.AppendLine("seta g_ascendantTeamBalance \"0\"");
            cfg.AppendLine("seta g_ascendantTeamLateJoinTime \"180\"");
            cfg.AppendLine("seta g_ascendantRoundDelay \"" + startDelay.Value + "\"");
            cfg.AppendLine("seta g_ascendantMatchDelay \"" + restDelay.Value + "\"");
            cfg.AppendLine("seta g_ascendantModeRotation \"" + (!tournament && rotationEnabled.Checked ? 1 : 0) + "\"");
            cfg.AppendLine("seta g_ascendantRotationModes \"" + rotationModes + "\"");
            cfg.AppendLine("seta g_ascendantRotationStruggleRounds \"" + rotationStruggleRounds.Value + "\"");
            cfg.AppendLine("seta g_ascendantRotationTeamRounds \"" + rotationTeamRounds.Value + "\"");
            cfg.AppendLine("seta g_ascendantRotationBRSoloRounds \"" + rotationBRSoloRounds.Value + "\"");
            cfg.AppendLine("seta g_ascendantRotationBRDuosRounds \"" + rotationBRDuosRounds.Value + "\"");
            cfg.AppendLine("set g_ascendantRotationProgress \"0\"");
            cfg.AppendLine("seta g_ascendantRandomMaps \"" + (!tournament && randomMaps.Checked ? 1 : 0) + "\"");
            cfg.AppendLine("seta g_ascendantRandomMapInterval \"" + randomMapInterval.Value + "\"");
            cfg.AppendLine("seta g_ascendantRotationMaps \"" + rotationMapChunks[0] + "\"");
            cfg.AppendLine("seta g_ascendantRotationMaps2 \"" + rotationMapChunks[1] + "\"");
            cfg.AppendLine("seta g_ascendantRotationMaps3 \"" + rotationMapChunks[2] + "\"");
            cfg.AppendLine("seta g_ascendantRotationMaps4 \"" + rotationMapChunks[3] + "\"");
            cfg.AppendLine("set g_ascendantRandomMapProgress \"0\"");
            cfg.AppendLine("seta g_ascendantAutoFill \"" + (autoFill.Checked ? 1 : 0) + "\"");
            cfg.AppendLine("seta g_ascendantAutoFillTarget \"" + fillTarget + "\"");
            cfg.AppendLine("seta g_ascendantBotDifficulty \"" + Clean(Convert.ToString(botDifficulty.SelectedItem)) + "\"");
            cfg.AppendLine("seta g_ascendantBattleRoyaleTime \"" + (battleRoyaleMinutes.Value * 60) + "\"");
            cfg.AppendLine("seta g_ascendantBattleRoyaleStartDelay \"" + battleRoyaleLobbyDelay.Value + "\"");
            cfg.AppendLine("seta sv_master1 \"master.ioquake3.org\"");
            return cfg.ToString();
        }

        private string SaveConfiguration(bool quiet)
        {
            if (randomMaps.Checked && SelectedRotationMaps().Length == 0)
                throw new InvalidOperationException(L("Selecciona al menos un mapa para la rotación.", "Select at least one map for rotation.", "Selecione pelo menos um mapa para a rotação."));
            if (mode.SelectedIndex == 5 && manualTournament.Checked)
            {
                int required = Convert.ToInt32(tournamentEntrants.Value);
                string[] names = tournamentSeedNames.Lines
                    .Take(required).Select(Clean).ToArray();
                if (names.Length != required || names.Any(String.IsNullOrWhiteSpace))
                    throw new InvalidOperationException(L("Escribe exactamente un nombre de jugador por cada plaza del torneo.", "Enter exactly one player name for every tournament slot.", "Digite exatamente um nome de jogador para cada vaga do torneio."));
                if (names.Any(name => name.Length > 35))
                    throw new InvalidOperationException(L("Cada nombre debe tener 35 caracteres o menos.", "Each player name must be 35 characters or fewer.", "Cada nome deve ter no máximo 35 caracteres."));
                if (names.Distinct(StringComparer.OrdinalIgnoreCase).Count() != required)
                    throw new InvalidOperationException(L("Los nombres de participantes no pueden repetirse.", "Tournament participant names must be unique.", "Os nomes dos participantes não podem se repetir."));
            }
            string gameFolder = Path.Combine(root, "ZEQ2");
            if (!Directory.Exists(gameFolder))
                throw new DirectoryNotFoundException(L("No se encontró la carpeta ZEQ2 junto al ejecutable.", "The ZEQ2 folder was not found next to the executable.", "A pasta ZEQ2 não foi encontrada ao lado do executável."));
            string path = Path.Combine(gameFolder, "ascendant_server_creator.cfg");
            File.WriteAllText(path, BuildConfig(), new UTF8Encoding(false));
            if (!quiet)
                status.Text = (L("Configuración guardada: ", "Configuration saved: ", "Configuração salva: ")) + Path.GetFileName(path);
            return path;
        }

        private void SendRconPacket(string command)
        {
            string key = CleanRconToken(rcon.Text);
            if (String.IsNullOrWhiteSpace(key))
                throw new InvalidOperationException(L("Escribe una clave RCON antes de enviar comandos.", "Enter an RCON password before sending commands.", "Digite uma senha RCON antes de enviar comandos."));
            if (String.IsNullOrWhiteSpace(command))
                throw new InvalidOperationException(L("Escribe un comando.", "Enter a command.", "Digite um comando."));

            byte[] text = Encoding.ASCII.GetBytes("rcon " + key + " " + command.Trim());
            byte[] packet = new byte[text.Length + 4];
            packet[0] = packet[1] = packet[2] = packet[3] = 255;
            Buffer.BlockCopy(text, 0, packet, 4, text.Length);
            using (UdpClient client = new UdpClient())
            {
                client.Send(packet, packet.Length, new IPEndPoint(IPAddress.Loopback, Convert.ToInt32(port.Value)));
            }
        }

        private void SendLiveCommand()
        {
            try
            {
                SendRconPacket(liveCommand.Text);
                status.Text = L("Comando enviado al servidor.", "Command sent to the server.", "Comando enviado ao servidor.");
            }
            catch (Exception ex)
            {
                MessageBox.Show(ex.Message, "ZEQ2 Ascendant", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        private void RestartLiveServer()
        {
            try
            {
                if (map.SelectedItem == null)
                    throw new InvalidOperationException(L("Selecciona un mapa.", "Select a map.", "Selecione um mapa."));
                SaveConfiguration(true);
                SendRconPacket("asc_restart 10 \"" + Clean(Convert.ToString(map.SelectedItem)) + "\" ascendant_server_creator.cfg");
                status.Text = L("Reinicio solicitado: cuenta regresiva de 10 segundos.", "Restart requested: 10-second countdown.", "Reinício solicitado: contagem de 10 segundos.");
            }
            catch (Exception ex)
            {
                MessageBox.Show(ex.Message, "ZEQ2 Ascendant", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        private void StartServer()
        {
            try
            {
                if (map.SelectedItem == null)
                    throw new InvalidOperationException(L("Selecciona un mapa.", "Select a map.", "Selecione um mapa."));
                if (String.IsNullOrWhiteSpace(hostname.Text))
                    throw new InvalidOperationException(L("Escribe el nombre público del servidor.", "Enter the public server name.", "Digite o nome público do servidor."));
                SaveConfiguration(true);
                string dedicated = Path.Combine(root, "ZEQ2AscendantDedicated.exe");
                if (!File.Exists(dedicated)) dedicated = Path.Combine(root, "ZEQ2Dedicated.exe");
                if (!File.Exists(dedicated))
                    throw new FileNotFoundException(L("No se encontró el servidor dedicado.", "Dedicated server executable was not found.", "O executável do servidor dedicado não foi encontrado."));

                ProcessStartInfo psi = new ProcessStartInfo();
                psi.FileName = dedicated;
                psi.WorkingDirectory = root;
                psi.UseShellExecute = true;
                psi.Arguments = "+set dedicated " + (publicServer.Checked ? "2" : "1")
                    + " +set net_port " + port.Value
                    + " +set g_allowVote " + (allowVote.Checked ? "1" : "0")
                    + " +set rconPassword \"" + CleanRconToken(rcon.Text) + "\""
                    + " +exec ascendant_server_creator.cfg +map \"" + Clean(Convert.ToString(map.SelectedItem)) + "\"";
                Process.Start(psi);
                status.Text = L("Servidor iniciado.", "Server started.", "Servidor iniciado.");

				if (!String.IsNullOrWhiteSpace(rcon.Text))
				{
					MessageBox.Show(
						L("La consola del juego está desactivada. El servidor iniciado recibe la configuración administrativa automáticamente. Para administrarlo, utiliza el panel de Server Creator.",
						  "The game console is disabled. The launched server receives the administrative settings automatically. Use the Server Creator panel to manage it.",
						  "O console do jogo está desativado. O servidor iniciado recebe a configuração administrativa automaticamente. Use o painel do Server Creator para administrá-lo."),
						"ZEQ2 Ascendant", MessageBoxButtons.OK, MessageBoxIcon.Information);
				}
            }
            catch (Exception ex)
            {
                MessageBox.Show(ex.Message, "ZEQ2 Ascendant", MessageBoxButtons.OK, MessageBoxIcon.Error);
                status.Text = L("No se pudo iniciar el servidor.", "The server could not be started.", "Não foi possível iniciar o servidor.");
            }
        }

        [STAThread]
        private static void Main()
        {
            // Use logical Windows pixels, including on scaled desktops.
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm());
        }


    }
}
