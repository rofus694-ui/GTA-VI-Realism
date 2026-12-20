using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Automation;
using System.Windows.Markup;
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
        foreach (var name in new[] {"Law", "Fear", "Damage"}) {
            var choice = (RadioButton)window.FindName(name);
            choice.Checked += delegate {
                tab = choice.Name == "Law" ? 0 : choice.Name == "Fear" ? 1 : 2;
                Display();
            };
        }
        ((Button)window.FindName("Defaults")).Click += delegate {
            values.Clear();
            Display();
            status.Text = "Defaults selected. Apply to save them.";
        };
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
        apply.Content = installed ? "Save & update" : "Install mod";
        ((Button)window.FindName("Uninstall")).IsEnabled = installed;
    }
    void SelectFolder(string path)
    {
        folder = path;
        var field = (TextBlock)window.FindName("Folder");
        field.Text = path;
        field.ToolTip = path;
        values.Clear();
        status.Text = "Alpha 0.1  ·  Story Mode 1.0.2.1  ·  Close the game before installing or updating.";
        if (!Directory.Exists(folder)) status.Text = "Choose your VODKA mods folder with Browse.";
        Run(delegate {
            if (File.Exists(At(Config))) {
                foreach (var line in File.ReadAllLines(At(Config))) {
                    var pair = line.Split('=');
                    int n;
                    if (pair.Length == 2 && int.TryParse(pair[1], out n)) values[pair[0].Trim()] = n;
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

    void Row(string title, string description, FrameworkElement control)
    {
        var grid = new DockPanel();
        control.Margin = new Thickness(14, 0, 0, 0);
        AutomationProperties.SetName(control, title);
        DockPanel.SetDock(control, Dock.Right);
        grid.Children.Add(control);
        var label = new StackPanel {VerticalAlignment=VerticalAlignment.Center};
        label.Children.Add(new TextBlock {Text=title, FontSize=15, FontWeight=FontWeights.SemiBold});
        label.Children.Add(new TextBlock {Text=description, TextWrapping=TextWrapping.Wrap, FontSize=12.5,
            Foreground=BrushOf("#C7BFD4"), Margin=new Thickness(0,2,0,0)});
        grid.Children.Add(label);
        rows.Children.Add(new Border {Background=BrushOf("#231F30"), CornerRadius=new CornerRadius(8),
            Margin=new Thickness(0,0,0,5), Padding=new Thickness(16,7,16,7), Child=grid});
    }

    int Read(string key, int fallback, int low, int high)
    {
        int n;
        if (!values.TryGetValue(key, out n)) n = fallback;
        return values[key] = Math.Max(low, Math.Min(high, n));
    }
    void Toggle(string key, string title, string hint, bool on = true)
    {
        var box = new CheckBox {IsChecked=Read(key, on ? 1 : 0, 0, 1) == 1};
        box.Click += delegate { values[key] = box.IsChecked == true ? 1 : 0; };
        Row(title, hint, box);
    }
    void Range(string key, string title, string hint, int low, int high, int step, int initial, string unit)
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
        Row(title,hint,panel);
    }
    void Display()
    {
        rows.Children.Clear();
        ((ScrollViewer)window.FindName("Scroll")).ScrollToTop();
        if (tab == 0) {
            Toggle("Witnesses","Isolated robberies","Suppress new reports from a lone victim during a close hold-up.");
            Toggle("Sounds","Anonymous gunshots","Direct a nearby patrol to the sound when nobody saw the shooter.");
            Range("Hearing","Hearing range","Maximum distance for a sound-only witness.",10,120,5,65," m");
            Toggle("Radio","Officer radio delay","Give each officer time to report a new incident.");
            Range("Delay","Report time","Applies to police radio and vehicle sightings.",1,15,1,5," s");
            Toggle("Cars","Vehicle identification","Clear a new car sighting if every observer dies before reporting.");
            Toggle("Intervene","Police intervention","Nearby officers can respond when an NPC attacks you first.",false);
        } else if (tab == 1) {
            Toggle("Intimidation","Close-range surrender","Includes civilians, gang members and police officers.");
            Range("DistanceCm","Intimidation distance","Aim at someone on foot inside this range.",50,500,25,100,"");
            Range("Alone","Resistance in small groups","Chance for an armed NPC in a group of one to three to resist.",0,100,5,10,"%");
            Range("Group","Resistance in larger groups","Chance per armed NPC in a group of four or more.",0,100,5,50,"%");
        } else {
            Toggle("Injuries","Persistent injuries","Track injuries until the NPC despawns.");
            Range("Fatality","Headshot fatality","Target chance for detected head hits. Some hits are instantly fatal.",0,100,5,70,"%");
            Range("Unconscious","Time unconscious","Wake after a critical limb injury or a survived headshot.",5,120,5,30," s");
            Toggle("Movement","Leg injuries","Slow movement further when both legs are hurt.");
            Toggle("Arms","Arm injuries","Restrict weapon use and reporting while allowing flight.");
            Toggle("Pain","Pain reactions","Let injured NPCs cry out when hit or waking up.");
        }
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
        status.Text = "GTA VI Realism installed. Start Story Mode to use these settings.";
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
            for (int i = 0; i < 3; i++) {
                ui.tab = i;
                ui.Display();
            }
            if (ui.values.Count != 17) throw new Exception("Missing setting");
            ui.values["Delay"] = 9;
            ui.Install();
            if (new FileInfo(ui.At(Plugin)).Length < 1000 || new FileInfo(ui.At(Hook)).Length < 1000)
                throw new Exception("Missing embedded plugin or runtime");
            File.WriteAllText(ui.At(Hook), "existing");
            ui.SelectFolder(path);
            if (ui.values["Delay"] != 9) throw new Exception("Settings reload failed");
            ui.Install();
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
            content.Measure(new Size(820,754));
            content.Arrange(new Rect(0,0,820,754));
            content.UpdateLayout();
            var preview = new RenderTargetBitmap(820,754,96,96,PixelFormats.Pbgra32);
            preview.Render(content);
            var png = new PngBitmapEncoder();
            png.Frames.Add(BitmapFrame.Create(preview));
            using (var file = File.Create("build/preview.png")) png.Save(file);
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
