// Mon DJ.exe : lance loopMIDI, le service des ecrans des jogs et Mixxx,
// puis ferme le service et loopMIDI quand Mixxx se ferme.
// Compile avec le csc.exe de Windows (C# 5) : pas de syntaxe recente ici.
using System;
using System.Diagnostics;
using System.IO;
using System.Management;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows.Forms;

static class MonDJ
{
    const string PORT = "DDJ-1000 Screens";
    static string dossier = AppDomain.CurrentDomain.BaseDirectory;
    static StreamWriter journal;

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct MIDIINCAPS
    {
        public ushort wMid, wPid;
        public uint vDriverVersion;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szPname;
        public uint dwSupport;
    }
    [DllImport("winmm.dll")] static extern uint midiInGetNumDevs();
    [DllImport("winmm.dll", CharSet = CharSet.Unicode)]
    static extern uint midiInGetDevCaps(UIntPtr id, ref MIDIINCAPS caps, uint taille);

    static void Log(string texte)
    {
        try { journal.WriteLine(DateTime.Now.ToString("HH:mm:ss") + "  " + texte); journal.Flush(); }
        catch { }
    }

    static bool PortPret()
    {
        uint n = midiInGetNumDevs();
        for (uint i = 0; i < n; i++)
        {
            MIDIINCAPS c = new MIDIINCAPS();
            if (midiInGetDevCaps(new UIntPtr(i), ref c, (uint)Marshal.SizeOf(typeof(MIDIINCAPS))) == 0
                && c.szPname != null && c.szPname.IndexOf(PORT, StringComparison.OrdinalIgnoreCase) >= 0)
                return true;
        }
        return false;
    }

    static string Trouver(params string[] chemins)
    {
        foreach (string c in chemins)
        {
            string p = Environment.ExpandEnvironmentVariables(c);
            if (File.Exists(p)) return p;
        }
        return null;
    }

    static void TuerArbre(int pid)
    {
        try
        {
            ProcessStartInfo si = new ProcessStartInfo("taskkill", "/PID " + pid + " /T /F");
            si.CreateNoWindow = true; si.UseShellExecute = false;
            Process.Start(si).WaitForExit(5000);
        }
        catch (Exception e) { Log("taskkill : " + e.Message); }
    }

    static void ArreterService()
    {
        // tout python(w) qui fait tourner ecrans_ddj1000.py (y compris un ancien lancement a la main)
        try
        {
            using (ManagementObjectSearcher q = new ManagementObjectSearcher(
                "SELECT ProcessId, CommandLine FROM Win32_Process WHERE Name LIKE 'python%'"))
            {
                foreach (ManagementObject o in q.Get())
                {
                    object cl = o["CommandLine"];
                    if (cl != null && (cl.ToString().IndexOf("ecrans_ddj1000.py", StringComparison.OrdinalIgnoreCase) >= 0
                                       || cl.ToString().IndexOf("connexion_ddj.py", StringComparison.OrdinalIgnoreCase) >= 0))
                    {
                        try { Process.GetProcessById(Convert.ToInt32(o["ProcessId"])).Kill(); } catch { }
                    }
                }
            }
        }
        catch (Exception e) { Log("recherche du service : " + e.Message); }
    }

    static string Guillemets(string[] args)
    {
        StringBuilder sb = new StringBuilder();
        foreach (string a in args) sb.Append(" \"").Append(a.Replace("\"", "")).Append('"');
        return sb.ToString();
    }

    [STAThread]
    static int Main(string[] args)
    {
        bool premier;
        Mutex verrou = new Mutex(true, "MonDJ_Lanceur", out premier);
        if (!premier) return 0;   // deja lance : ne rien faire en double

        journal = new StreamWriter(Path.Combine(dossier, "mon_dj.log"), false, Encoding.UTF8);
        Log("Demarrage de Mon DJ");

        string mixxx = Trouver(@"%ProgramFiles%\Mixxx\mixxx.exe", @"%ProgramFiles(x86)%\Mixxx\mixxx.exe");
        if (mixxx == null)
        {
            Log("mixxx.exe introuvable");
            MessageBox.Show("Mixxx est introuvable dans Program Files.", "Mon DJ",
                MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        }
        if (Process.GetProcessesByName("mixxx").Length > 0)
        {
            Log("Mixxx est deja ouvert : rien a faire");
            return 0;
        }

        // 1. loopMIDI
        string loopmidi = Trouver(@"%ProgramFiles(x86)%\Tobias Erichsen\loopMIDI\loopMIDI.exe",
                                  @"%ProgramFiles%\Tobias Erichsen\loopMIDI\loopMIDI.exe");
        if (Process.GetProcessesByName("loopMIDI").Length == 0)
        {
            if (loopmidi == null) Log("loopMIDI.exe introuvable");
            else
            {
                ProcessStartInfo si = new ProcessStartInfo(loopmidi);
                si.WindowStyle = ProcessWindowStyle.Minimized;
                si.UseShellExecute = true;
                Process.Start(si);
                Log("loopMIDI demarre");
            }
        }
        else Log("loopMIDI etait deja ouvert");

        // 2. attendre le port (Mixxx ne cherche ses ports qu'a l'ouverture)
        Stopwatch sw = Stopwatch.StartNew();
        while (!PortPret() && sw.ElapsedMilliseconds < 15000) Thread.Sleep(250);
        Log(PortPret() ? "port '" + PORT + "' pret apres " + sw.ElapsedMilliseconds + " ms"
                       : "port '" + PORT + "' introuvable apres 15 s (on continue quand meme)");

        // 3. service des ecrans, sans fenetre
        ArreterService();
        Process service = null;
        string pyw = Path.Combine(dossier, @"outils\venv\Scripts\pythonw.exe");
        string script = Path.Combine(dossier, @"ecrans\ecrans_ddj1000.py");
        if (File.Exists(pyw) && File.Exists(script))
        {
            ProcessStartInfo si = new ProcessStartInfo(pyw, "\"" + script + "\"");
            si.WorkingDirectory = dossier;
            si.UseShellExecute = false;
            si.CreateNoWindow = true;
            service = Process.Start(si);
            Log("service des ecrans demarre (pid " + service.Id + ")");
        }
        else Log("service des ecrans introuvable : " + pyw + " / " + script);

        // 4. connexion facon rekordbox au DDJ (avant Mixxx : Mixxx 2.6 ne lit pas les SysEx)
        string connexion = Path.Combine(dossier, @"outils\connexion_ddj.py");
        string etat = Path.Combine(dossier, @"outils\connexion_ddj.etat");
        try { File.Delete(etat); } catch { }
        if (File.Exists(pyw) && File.Exists(connexion))
        {
            ProcessStartInfo si = new ProcessStartInfo(pyw, "\"" + connexion + "\" mixxx");
            si.WorkingDirectory = dossier;
            si.UseShellExecute = false;
            si.CreateNoWindow = true;
            Process.Start(si);
            Stopwatch sc = Stopwatch.StartNew();
            while (!File.Exists(etat) && sc.ElapsedMilliseconds < 15000) Thread.Sleep(50);
            string resultat = "pas de reponse";
            try { Thread.Sleep(50); resultat = File.ReadAllText(etat).Trim(); } catch { }
            Log("connexion au DDJ : " + resultat + " (" + sc.ElapsedMilliseconds + " ms)");
        }

        // 5. Mixxx
        int code = 0;
        try
        {
            string extra = "";
            try { extra = File.ReadAllText(Path.Combine(dossier, @"outils\mixxx_args.txt")).Trim(); } catch { }
            string arguments = ("--log-flush-level info " + extra + " " + Guillemets(args)).Trim();
            ProcessStartInfo si = new ProcessStartInfo(mixxx, arguments);
            si.WorkingDirectory = Path.GetDirectoryName(mixxx);
            si.UseShellExecute = false;
            Process m = Process.Start(si);
            Log("Mixxx ouvert");
            m.WaitForExit();
            // Mixxx peut se relancer lui-meme : attendre qu'il n'en reste aucun
            while (Process.GetProcessesByName("mixxx").Length > 0) Thread.Sleep(1000);
            Log("Mixxx ferme");
        }
        catch (Exception e)
        {
            Log("Mixxx : " + e.Message);
            code = 1;
        }

        // 6. tout fermer
        if (service != null && !service.HasExited) TuerArbre(service.Id);
        ArreterService();
        Log("service des ecrans arrete");
        foreach (Process p in Process.GetProcessesByName("loopMIDI"))
        {
            try { p.Kill(); p.WaitForExit(5000); } catch { }
        }
        Log("loopMIDI ferme");
        journal.Close();
        GC.KeepAlive(verrou);
        return code;
    }
}
