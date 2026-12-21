using System;
using System.IO;
using System.Diagnostics;
using System.Reflection;
using System.Security.Principal;
using System.Windows.Forms;

class ChannelBrowserInstaller
{
    static bool IsAdmin()
    {
        using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
            return new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator);
    }

    static void Extract(string resource, string path)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        using (Stream source = Assembly.GetExecutingAssembly().GetManifestResourceStream(resource))
        {
            if (source == null) throw new IOException("Ficheiro do instalador em falta: " + resource);
            using (FileStream output = File.Create(path)) source.CopyTo(output);
        }
    }

    [STAThread]
    static void Main()
    {
        Application.EnableVisualStyles();
        if (Process.GetProcessesByName("FL64").Length > 0 || Process.GetProcessesByName("FL").Length > 0)
        {
            MessageBox.Show("Guarda o projeto e fecha o FL Studio antes de instalar.", "Channel Browser");
            return;
        }
        if (!IsAdmin())
        {
            try { Process.Start(new ProcessStartInfo(Assembly.GetExecutingAssembly().Location) { UseShellExecute = true, Verb = "runas" }); }
            catch (Exception) { MessageBox.Show("A instalação foi cancelada.", "Channel Browser"); }
            return;
        }
        string root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonProgramFiles), "VST3");
        string target = Path.Combine(root, "Channel Browser.vst3");
        string stage = Path.Combine(root, "ChannelBrowser-stage-" + Guid.NewGuid().ToString("N"));
        string backup = Path.Combine(root, "ChannelBrowser-backup-" + DateTime.Now.ToString("yyyyMMdd-HHmmss") + "-" + Guid.NewGuid().ToString("N").Substring(0, 6));
        bool saved = false;
        try
        {
            Directory.CreateDirectory(stage);
            Extract("plugin", Path.Combine(stage, "Contents", "x86_64-win", "Channel Browser.vst3"));
            Extract("scanner", Path.Combine(stage, "Contents", "Resources", "ChannelBrowserScanner.exe"));
            Extract("metadata", Path.Combine(stage, "Contents", "Resources", "moduleinfo.json"));
            if (File.Exists(target)) { File.Move(target, backup); saved = true; }
            else if (Directory.Exists(target)) { Directory.Move(target, backup); saved = true; }
            Directory.Move(stage, target);
            MessageBox.Show("Channel Browser instalado com o scanner e os recursos. Abre o FL Studio e atualiza a lista de plugins VST3.\n\n" + (saved ? "Versão anterior guardada em " + backup : "Instalação concluída."), "Channel Browser");
        }
        catch (Exception ex)
        {
            try
            {
                if (saved && !File.Exists(target) && !Directory.Exists(target))
                {
                    if (File.Exists(backup)) File.Move(backup, target);
                    else if (Directory.Exists(backup)) Directory.Move(backup, target);
                }
                if (Directory.Exists(stage)) Directory.Delete(stage, true);
            }
            catch (Exception) { }
            MessageBox.Show("Não foi possível concluir a instalação.\n" + ex.Message + (saved ? "\nCópia anterior: " + backup : ""), "Channel Browser");
        }
    }
}

