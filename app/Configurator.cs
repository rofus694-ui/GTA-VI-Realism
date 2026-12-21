using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Automation;
using System.Windows.Markup;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using Forms = System.Windows.Forms;

internal sealed class Configurator
{
    const string Plugin = "GTAVIRealism.asi";
    const string Config = "GTAVIRealism.ini";
    const string Hook = "ViceHook.dll";
    readonly Window window;
    readonly StackPanel rows;
    readonly TextBlock status;
    readonly Button apply;
    readonly Dictionary<string,int> values = new Dictionary<string,int>();
    string folder;
    int tab;

    static Stream Resource(string name)
    {
        return Assembly.GetExecutingAssembly().GetManifestResourceStream(name);
    }

    Configurator(string initial)
    {
        using (var stream = Resource("Window.xaml")) window = (Window)XamlReader.Load(stream);
        window.MaxHeight = SystemParameters.WorkArea.Height;
        window.MaxWidth = SystemParameters.WorkArea.Width;
        rows = (StackPanel)window.FindName("Rows");
        status = (TextBlock)window.FindName("Status");
        apply = (Button)window.FindName("Apply");
        foreach (var name in new[] {"Law", "Fear", "Damage", "Hero"}) {
            var choice = (RadioButton)window.FindName(name);
            choice.Checked += delegate {
                tab = choice.Name == "Law" ? 0 : choice.Name == "Fear" ? 1 : choice.Name == "Damage" ? 2 : 3;
                Display();
            };
        }
        ((Button)window.FindName("Defaults")).Click += delegate {
            values.Clear();
            Display();
            status.Text = "All tabs reset. Save to apply the defaults.";
        };
        ((Button)window.FindName("Disable")).Click += delegate { DisableAll(); };
        ((Button)window.FindName("Browse")).Click += delegate {
            using (var picker = new Forms.FolderBrowserDialog()) {
                picker.Description = "Choose VODKA's mods folder";
                picker.SelectedPath = folder;
                if (picker.ShowDialog() == Forms.DialogResult.OK) SelectFolder(picker.SelectedPath);
            }
        };
        apply.Click += delegate { Run(Install); };
        ((Button)window.FindName("Uninstall")).Click += delegate { Run(Uninstall); };
        SelectFolder(initial);
    }

    void Run(Action operation)
    {
        try { operation(); }
        catch (Exception ex) { status.Text = ex.Message; }
    }

    string At(string name) { return Path.Combine(folder, name); }
    void Buttons()
    {
        bool installed = File.Exists(At(Plugin));
        apply.Content = installed ? "Save changes" : "Install mod";
        ((Button)window.FindName("Uninstall")).IsEnabled = installed;
    }
    void SelectFolder(string path)
    {
        folder = path;
        var field = (TextBlock)window.FindName("Folder");
        field.Text = path;
        field.ToolTip = path;
        values.Clear();
        status.Text = "Alpha 0.9   ·   Story Mode 1.0.2.1   ·   Close the game before applying changes.";
        if (!Directory.Exists(folder)) status.Text = "Click Change folder to select your VODKA mods folder.";
        Run(delegate {
            if (File.Exists(At(Config))) {
                foreach (var line in File.ReadAllLines(At(Config))) {
                    var pair = line.Split('=');
                    int n;
                    if (pair.Length == 2 && pair[0].Trim() != "Unconscious" && int.TryParse(pair[1], out n)) values[pair[0].Trim()] = n;
                }
            }
        });
        Buttons();
        Display();
    }

    static Brush BrushOf(string hex)
    {
        return (Brush)new BrushConverter().ConvertFromString(hex);
    }

    void Row(string title, string description, FrameworkElement control, bool enabled = true)
    {
        var grid = new DockPanel();
        control.Margin = new Thickness(14, 0, 0, 0);
        AutomationProperties.SetName(control, title);
        DockPanel.SetDock(control, Dock.Right);
        grid.Children.Add(control);
        var label = new StackPanel {VerticalAlignment=VerticalAlignment.Center};
        label.Children.Add(new TextBlock {Text=title, FontSize=14, FontWeight=FontWeights.SemiBold});
        if (description.Length > 0) label.Children.Add(new TextBlock {Text=description, TextWrapping=TextWrapping.Wrap,
            FontSize=12, Foreground=BrushOf("#C7BFD4"), Margin=new Thickness(0,1,0,0)});
        grid.Children.Add(label);
        int spacing = tab == 2 ? 5 : 7;
        rows.Children.Add(new Border {BorderBrush=BrushOf("#35303F"), IsEnabled=enabled, Opacity=enabled ? 1 : .45,
            BorderThickness=new Thickness(0, rows.Children.Count == 0 ? 0 : 1, 0, 0),
            Padding=new Thickness(0,spacing,0,spacing), Child=grid});
    }

    int Read(string key, int fallback, int low, int high)
    {
        int n;
        if (!values.TryGetValue(key, out n)) n = fallback;
        return values[key] = Math.Max(low, Math.Min(high, n));
    }
    void Toggle(string key, string title, string hint, bool on = true, bool enabled = true)
    {
        var box = new CheckBox {IsChecked=Read(key, on ? 1 : 0, 0, 1) == 1};
        box.Click += delegate {
            values[key] = box.IsChecked == true ? 1 : 0;
            if (key == "Superhero" || key == "Intimidation" || key == "Injuries" ||
                key == "Sounds" || key == "Cars" || key == "Radio") Display(false);
        };
        Row(title, hint, box, enabled);
    }
    void Range(string key, string title, string hint, int low, int high, int step, int initial, string unit, bool enabled = true)
    {
        var panel = new StackPanel {Orientation=Orientation.Horizontal, VerticalAlignment=VerticalAlignment.Center};
        var number = new TextBlock {Width=66, FontWeight=FontWeights.SemiBold, TextAlignment=TextAlignment.Center,
            VerticalAlignment=VerticalAlignment.Center, Foreground=BrushOf("#FFC19E")};
        var minus = new Button {Content="−", Width=34, Padding=new Thickness(0,6,0,6)};
        var plus = new Button {Content="+", Width=34, Padding=minus.Padding};
        AutomationProperties.SetName(minus, "Decrease " + title);
        AutomationProperties.SetName(plus, "Increase " + title);
        Action<int> set = delegate(int n) {
            values[key] = Math.Max(low, Math.Min(n, high));
            number.Text = key == "DistanceCm" ? (values[key] / 100.0).ToString("0.##") + " m" : values[key] + unit;
            minus.IsEnabled = values[key] > low;
            plus.IsEnabled = values[key] < high;
        };
        minus.Click += delegate { set(values[key] - step); };
        plus.Click += delegate { set(values[key] + step); };
        set(Read(key, initial, low, high));
        panel.Children.Add(minus);
        panel.Children.Add(number);
        panel.Children.Add(plus);
        Row(title,hint,panel,enabled);
    }

    static bool ValidKey(int vk)
    {
        return (vk >= 0x71 && vk <= 0x7B) ||
            (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9');
    }

    void Hotkey(bool enabled)
    {
        int vk = Read("HeroKey",0x71,0,255);
        if (!ValidKey(vk)) vk = values["HeroKey"] = 0x71;
        var button = new Button {MinWidth=130, Padding=new Thickness(12,7,12,7), Foreground=BrushOf("#FFC19E")};
        bool listening = false;
        Action finish = delegate {
            listening = false;
            button.Content = vk >= 0x71 ? "F" + (vk - 0x6F) : ((char)vk).ToString();
        };
        finish();
        button.Click += delegate {
            button.Focus();
            listening = true;
            button.Content = "Press a key…";
        };
        button.LostKeyboardFocus += delegate { finish(); };
        button.PreviewKeyDown += delegate(object sender, KeyEventArgs e) {
            if (!listening || e.Key == Key.Tab) return;
            if (e.Key == Key.Escape) { e.Handled = true; finish(); return; }
            if (Keyboard.Modifiers != ModifierKeys.None) return;
            e.Handled = true;
            int choice = KeyInterop.VirtualKeyFromKey(e.Key == Key.System ? e.SystemKey : e.Key);
            if (!ValidKey(choice)) { button.Content = "Try another key"; return; }
            vk = values["HeroKey"] = choice;
            finish();
        };
        Row("Toggle key","Click the key, then press a letter, number or F2–F12. Esc cancels.",button,enabled);
    }
    void Display(bool scrollToTop = true)
    {
        rows.Children.Clear();
        if (scrollToTop) ((ScrollViewer)window.FindName("Scroll")).ScrollToTop();
        if (tab == 0) {
            Toggle("Witnesses","Isolated robberies","A lone victim flees without calling the police.");
            Toggle("Interviews","Store robbery questions","Holster your weapon. Use the left or right arrow to direct a nearby officer.",values["Witnesses"] == 1);
            Toggle("Sounds","Anonymous gunshots","Each person who only hears a burst has a 50% chance to report the location.");
            Range("Hearing","Hearing range","",10,120,5,65," m",values["Sounds"] == 1);
            Toggle("Defense","Officer self-defense","Officers can engage an armed threat before their backup call goes through.",values["Witnesses"] == 1 || Read("Radio",1,0,1) == 1);
            Toggle("Radio","Police radio delay","Officers need time to call for backup.");
            Toggle("Cars","Vehicle identification","Officers must finish reporting your car for police to remember it.");
            Range("Delay","Time to report","Shared by radio calls and vehicle sightings.",1,15,1,5," s",
                values["Radio"] == 1 || values["Cars"] == 1);
            Toggle("Intervene","Police intervention","Officers can respond when an NPC attacks you first.",false);
        } else if (tab == 1) {
            Toggle("Intimidation","Surrender at gunpoint","After a knockout, aim at a survivor to stop them fleeing. Lower your gun to let them go.");
            bool enabled = values["Intimidation"] == 1;
            Range("DistanceCm","Close range","Applies to NPCs who haven’t been knocked out.",50,500,25,100,"",enabled);
            Range("Alone","Resistance · 1–3 people","Chance an armed person resists when threatened.",0,100,5,10,"%",enabled);
            Range("Group","Resistance · 4 or more","Each armed person gets one chance per encounter.",0,100,5,50,"%",enabled);
        } else if (tab == 2) {
            Toggle("Injuries","Persistent injuries","Press F6 in game to inspect injuries. Use F7 if F6 is your Superhero key.");
            bool enabled = values["Injuries"] == 1;
            Toggle("Shotgun","Shotgun limb loss","Includes fresh shotgun hits to a leg after an NPC dies.",true,enabled);
            Toggle("Neck","Neck wounds","Use a standing or grounded reaction for up to five seconds. Further hits can be lethal.",true,enabled);
            Range("Blackout","First critical hit","Applies to the torso or one arm. Legs, feet and both arms always trigger a blackout.",0,100,5,35,"%",enabled);
            Range("Fatality","Headshot fatality","",0,100,5,70,"%",enabled);
            Row("Time unconscious","Ten seconds of active play, even in slow motion. Further hits still deal damage.",
                new TextBlock {Text="10 s",Foreground=BrushOf("#FFBEA4")},enabled);
            Toggle("Movement","Injured movement","One side causes a limp. Hits to both feet or legs trigger a backward crawl.",true,enabled);
            Toggle("Arms","Arm injuries","Support an injured wrist or elbow while walking. Elbow injuries take priority.",true,enabled);
            Toggle("Pain","Pain sounds","Play pain cries and a close-range gasp for neck wounds.",true,enabled);
        } else {
            Toggle("Superhero","Enable Superhero hotkey","Starts off in game. Press the key once to activate and again to resume.");
            Hotkey(values["Superhero"] == 1);
            Row("Slow motion","Keeps you moving on foot. Movement assist uses 20% if the normal adjustment fails.",
                new TextBlock {Text="5% / 20%",Foreground=BrushOf("#FFBEA4")});
            Row("Gunfire","Use your usual controls. The game handles shots, ammo and impacts.",
                new TextBlock {Text="Standard",Foreground=BrushOf("#FFBEA4")});
        }
    }

    static readonly string[] Features = {"Witnesses", "Sounds", "Radio", "Cars", "Intervene", "Interviews", "Defense",
        "Intimidation", "Injuries", "Superhero"};
    void DisableAll()
    {
        foreach (var key in Features) values[key] = 0;
        Display();
        status.Text = "All features off. Save to stop Realism on the next launch. Your tuning is preserved.";
    }

    void Install()
    {
        if (!Directory.Exists(folder)) throw new IOException("Choose an existing VODKA mods folder.");
        var files = new List<string> {Config, Plugin};
        if (!File.Exists(At(Hook))) files.Insert(0, Hook);
        var written = new List<string>();
        var replaced = new HashSet<string>();
        string suffix = "." + Guid.NewGuid().ToString("N");
        try {
            foreach (string file in files) {
                using (var output = new FileStream(At(file + suffix), FileMode.CreateNew, FileAccess.Write)) {
                    if (file == Config) {
                        using (var writer = new StreamWriter(output, Encoding.ASCII)) {
                            writer.WriteLine("[Realism]");
                            foreach (var pair in values) writer.WriteLine(pair.Key + "=" + pair.Value);
                        }
                    } else using (var input = Resource(file)) input.CopyTo(output);
                }
            }
            foreach (string file in files) {
                if (file != Hook && File.Exists(At(file))) {
                    File.Replace(At(file + suffix), At(file), At(file + suffix + ".bak"));
                    replaced.Add(file);
                } else File.Move(At(file + suffix), At(file));
                written.Add(file);
            }
        } catch {
            written.Reverse();
            foreach (var file in written) {
                if (replaced.Contains(file)) File.Replace(At(file + suffix + ".bak"), At(file), null);
                else File.Delete(At(file));
            }
            throw;
        } finally {
            foreach (var file in files) File.Delete(At(file + suffix));
        }
        foreach (var file in replaced) File.Delete(At(file + suffix + ".bak"));
        Buttons();
        bool disabled = Array.TrueForAll(Features, key => values.ContainsKey(key) && values[key] == 0);
        status.Text = disabled ? "All features off. Realism will skip gameplay checks on the next launch."
            : "GTA VI Realism installed. Start Story Mode to use these settings.";
    }

    void Uninstall()
    {
        File.Delete(At(Plugin));
        Buttons();
        status.Text = "Mod removed. Your preferences and shared ViceHook installation are saved.";
    }

    static int Test()
    {
        string path = Path.Combine(Path.GetTempPath(), "Realism-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(path);
        try {
            var ui = new Configurator(path);
            for (int i = 0; i < 4; i++) {
                ui.tab = i;
                ui.Display();
            }
            if (ui.values.Count != 23 || ui.values["Blackout"] != 35 || ui.values["HeroKey"] != 0x71) throw new Exception("Missing setting");
            ui.values["Blackout"] = 15;
            ui.values["Delay"] = 9;
            ui.values["HeroKey"] = 0x76;
            ui.Install();
            if (new FileInfo(ui.At(Plugin)).Length < 1000 || new FileInfo(ui.At(Hook)).Length < 1000)
                throw new Exception("Missing embedded plugin or runtime");
            File.WriteAllText(ui.At(Hook), "existing");
            ui.SelectFolder(path);
            if (ui.values["Blackout"] != 15 || ui.values["Delay"] != 9 || ui.values["HeroKey"] != 0x76) throw new Exception("Settings reload failed");
            ui.DisableAll();
            ui.Install();
            ui.SelectFolder(path);
            if (Array.Exists(Features, key => ui.values[key] != 0) || ui.values["HeroKey"] != 0x76 ||
                ui.values["Delay"] != 9) throw new Exception("Disable all did not persist correctly");
            ui.Uninstall();
            if (File.Exists(ui.At(Plugin)) || File.ReadAllText(ui.At(Hook)) != "existing")
                throw new Exception("Uninstall touched the shared hook or left the plugin");
            ui.tab = 0;
            ui.SelectFolder(path);
            ui.values.Clear();
            ui.Display();
            ((TextBlock)ui.window.FindName("Folder")).Text = @"%LOCALAPPDATA%\VODKA\mods";
            var content = (Grid)ui.window.Content;
            content.Background = ui.window.Background;
            foreach (var name in new[] {"Law", "Damage", "Hero"}) {
                ((RadioButton)ui.window.FindName(name)).IsChecked = true;
                content.Measure(new Size(790,660));
                content.Arrange(new Rect(0,0,790,660));
                content.UpdateLayout();
                var preview = new RenderTargetBitmap(790,660,96,96,PixelFormats.Pbgra32);
                preview.Render(content);
                var png = new PngBitmapEncoder();
                png.Frames.Add(BitmapFrame.Create(preview));
                string pathName = name == "Law" ? "preview" : name;
                using (var file = File.Create("build/" + pathName + ".png")) png.Save(file);
            }
            return 0;
        } finally {
            foreach (var file in Directory.GetFiles(path)) File.Delete(file);
            Directory.Delete(path);
        }
    }
    [STAThread]
    static int Main(string[] args)
    {
        var app = new Application();
        if (args.Length == 1 && args[0] == "--self-test") {
            try { return Test(); }
            catch (Exception ex) { File.WriteAllText("build/test-error.txt", ex.ToString()); return 1; }
        }
        var ui = new Configurator(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"VODKA","mods"));
        return app.Run(ui.window);
    }
}
