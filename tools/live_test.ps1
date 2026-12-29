# Drives the real FromZero.exe window and native dialogs with window messages.
# Usage: .\tools\live_test.ps1 [-Exe dist\FromZero.exe] [-Shots <dir>]
# Runs on a hidden desktop by default. -Visible uses the current desktop and also
# checks that OPEN FOLDER launches Explorer. User data goes to a temporary FROMZERO_HOME.
param([string]$Exe = "$PSScriptRoot\..\dist\FromZero.exe", [string]$Shots = "$env:TEMP\fz_live_shots",
      [switch]$Visible, [string]$Log)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path $Exe).Path
if (-not $Visible -and -not $Log) {
    Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public class HiddenDesk {
 [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)] struct SI { public int cb; public string r, desk, title; public int x,y,w,h,cx,cy,fill,flags; public short show, cb2; public IntPtr r2, i, o, e; }
 [StructLayout(LayoutKind.Sequential)] struct PI { public IntPtr p, t; public int pid, tid; }
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr CreateDesktopW(string n, IntPtr d, IntPtr m, int f, uint a, IntPtr s);
 [DllImport("user32.dll")] static extern bool CloseDesktop(IntPtr d);
 [DllImport("kernel32.dll", CharSet=CharSet.Unicode)] static extern bool CreateProcessW(string a, string c, IntPtr pa, IntPtr ta, bool inh, uint f, IntPtr env, string dir, ref SI si, out PI pi);
 [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr h, uint ms);
 [DllImport("kernel32.dll")] static extern bool GetExitCodeProcess(IntPtr h, out int c);
 public static int Run(string cmd) {
   string n = "fztest" + Environment.TickCount; IntPtr d = CreateDesktopW(n, IntPtr.Zero, IntPtr.Zero, 0, 0x10000000, IntPtr.Zero);
   if (d == IntPtr.Zero) throw new Exception("CreateDesktop failed");
   var si = new SI(); si.cb = Marshal.SizeOf(si); si.desk = n; PI pi;
   if (!CreateProcessW(null, cmd, IntPtr.Zero, IntPtr.Zero, false, 0x08000000, IntPtr.Zero, null, ref si, out pi)) throw new Exception("CreateProcess failed");
   WaitForSingleObject(pi.p, 300000); int c; GetExitCodeProcess(pi.p, out c); CloseDesktop(d); return c; }
}
'@
    $logf = Join-Path $env:TEMP "fz_live_$PID.log"
    $code = [HiddenDesk]::Run("powershell.exe -NoProfile -ExecutionPolicy Bypass -Command `"& '$PSCommandPath' -Exe '$Exe' -Shots '$Shots' -Log '$logf' *>&1 | Out-File -Encoding utf8 '$logf'; exit `$LASTEXITCODE`"")
    Get-Content $logf -Encoding utf8; Remove-Item $logf
    exit $code
}
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System; using System.Text; using System.Runtime.InteropServices; using System.Drawing; using System.Collections.Generic; using System.Threading;
public class L {
 public delegate bool EP(IntPtr h, IntPtr l);
 [StructLayout(LayoutKind.Sequential)] public struct R { public int l,t,r,b; }
 [StructLayout(LayoutKind.Sequential)] public struct P { public int x,y; }
 [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
 [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, string l);
 [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out R r);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
 [DllImport("user32.dll")] static extern bool EnumWindows(EP e, IntPtr l);
 [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr h, EP e, IntPtr l);
 [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
 [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32.dll")] static extern IntPtr GetParent(IntPtr h);
 [DllImport("user32.dll")] static extern int GetDlgCtrlID(IntPtr h);
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
 [DllImport("user32.dll")] public static extern int GetGuiResources(IntPtr h, int f);
 [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
 [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h,int x,int y,int w,int hh,bool r);
 [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h,int c);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] static extern IntPtr GetWindowDpiAwarenessContext(IntPtr h);
 [DllImport("user32.dll")] static extern bool AreDpiAwarenessContextsEqual(IntPtr a, IntPtr b);
 [DllImport("kernel32.dll")] static extern IntPtr GlobalAlloc(uint f, UIntPtr n);
 [DllImport("kernel32.dll")] static extern IntPtr GlobalLock(IntPtr h);
 [DllImport("kernel32.dll")] static extern bool GlobalUnlock(IntPtr h);
 [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint a, bool i, int pid);
 [DllImport("kernel32.dll")] static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr a, UIntPtr n, uint t, uint pr);
 [DllImport("kernel32.dll")] static extern bool WriteProcessMemory(IntPtr p, IntPtr a, int[] b, UIntPtr n, out UIntPtr w);
 [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
 public static string Cls(IntPtr h){var s=new StringBuilder(256);GetClassNameW(h,s,256);return s.ToString();}
 public static string Txt(IntPtr h){var s=new StringBuilder(512);GetWindowTextW(h,s,512);return s.ToString();}
 public static bool PerMonitorV2(IntPtr h){return AreDpiAwarenessContextsEqual(GetWindowDpiAwarenessContext(h),(IntPtr)(-4));}
 public static IntPtr Find(int pid,string cls,string title){IntPtr f=IntPtr.Zero;EnumWindows((h,x)=>{uint p;GetWindowThreadProcessId(h,out p);
   if((pid==0||p==pid)&&IsWindowVisible(h)&&Cls(h)==cls&&(title==null||Txt(h).Contains(title))){f=h;return false;}return true;},IntPtr.Zero);return f;}
 public static IntPtr Wait(int pid,string cls,string title){for(int i=0;i<80;i++){var h=Find(pid,cls,title);if(h!=IntPtr.Zero)return h;Thread.Sleep(100);}return IntPtr.Zero;}
 public static IntPtr Kid(IntPtr w,string c,int id){IntPtr f=IntPtr.Zero;EnumChildWindows(w,(h,x)=>{if(Cls(h)==c&&IsWindowVisible(h)&&(id<0||GetDlgCtrlID(h)==id)){f=h;return false;}return true;},IntPtr.Zero);return f;}
 public static void Post(IntPtr h,uint m,int w){PostMessageW(h,m,(IntPtr)w,IntPtr.Zero);Thread.Sleep(250);}
 public static void Type(IntPtr h,string s){foreach(char c in s)PostMessageW(h,0x102,(IntPtr)c,IntPtr.Zero);Thread.Sleep(250);}
 [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a,uint b,bool f);
 [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] s);
 [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] s);
 [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
 // Sets modifier state on the target thread only, so no global keystrokes are injected.
 public static bool Chord(IntPtr h,params byte[] k){
   uint pid; uint t=GetWindowThreadProcessId(h,out pid), me=GetCurrentThreadId();
   if(!AttachThreadInput(me,t,true))return false;
   var old=new byte[256];GetKeyboardState(old);var s=new byte[256];
   for(int i=0;i<k.Length-1;i++){s[k[i]]=0x80;s[k[i]==0x11?0xA2:0xA0]=0x80;}
   SetKeyboardState(s);
   PostMessageW(h,0x100,(IntPtr)k[k.Length-1],(IntPtr)1);Thread.Sleep(400);
   SetKeyboardState(old);AttachThreadInput(me,t,false);Thread.Sleep(100);return true;}
 public static void Click(IntPtr h,int x,int y){var l=(IntPtr)((y<<16)|x);PostMessageW(h,0x200,IntPtr.Zero,l);PostMessageW(h,0x201,(IntPtr)1,l);PostMessageW(h,0x202,IntPtr.Zero,l);Thread.Sleep(300);}
 public static void SetFile(IntPtr d,string path){Thread.Sleep(800);var e=Kid(d,"Edit",-1);SendMessageW(e,0x0C,IntPtr.Zero,path);SendMessageW(GetParent(e),0x111,(IntPtr)((0x300<<16)|(GetDlgCtrlID(e)&0xFFFF)),e);Thread.Sleep(300);PostMessageW(d,0x111,(IntPtr)1,IntPtr.Zero);Thread.Sleep(1200);}
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, StringBuilder l);
 public static void Filter(IntPtr d,int i,string first){Thread.Sleep(800);IntPtr cb=IntPtr.Zero;var seen=new StringBuilder();
   EnumChildWindows(d,(h,x)=>{if(Cls(h)=="ComboBox"){var s=new StringBuilder(1024);if((int)SendMessageW(h,0x149,IntPtr.Zero,IntPtr.Zero)<1000)SendMessageW(h,0x148,IntPtr.Zero,s);seen.Append(s+"|");if(s.ToString().Contains(first)){cb=h;return false;}}return true;},IntPtr.Zero);
   if(cb==IntPtr.Zero)throw new Exception("file type list not found: "+seen);
   var par=GetParent(cb);int id=GetDlgCtrlID(cb)&0xFFFF;
   SendMessageW(cb,0x14E,(IntPtr)i,IntPtr.Zero);
   SendMessageW(par,0x111,(IntPtr)((9<<16)|id),cb);SendMessageW(par,0x111,(IntPtr)((1<<16)|id),cb);
   Thread.Sleep(500);}
 public static void Drop(IntPtr h,string path){var b=Encoding.Unicode.GetBytes(path+"\0\0");var g=GlobalAlloc(0x42,(UIntPtr)(20+b.Length));var p=GlobalLock(g);
   Marshal.WriteInt32(p,0,20);Marshal.WriteInt32(p,16,1);Marshal.Copy(b,0,p+20,b.Length);GlobalUnlock(g);PostMessageW(h,0x233,g,IntPtr.Zero);Thread.Sleep(700);}
 public static void Dpi(int pid,IntPtr h,int dpi,int w,int hh){var pr=OpenProcess(0x28,false,pid);var a=VirtualAllocEx(pr,IntPtr.Zero,(UIntPtr)16,0x3000,4);UIntPtr o;
   WriteProcessMemory(pr,a,new[]{0,0,w,hh},(UIntPtr)16,out o);SendMessageW(h,0x2E0,(IntPtr)(dpi<<16|dpi),a);CloseHandle(pr);Thread.Sleep(500);}
 public static void Cap(IntPtr h,string p){R r;GetClientRect(h,out r);using(var b=new Bitmap(r.r,r.b))using(var g=Graphics.FromImage(b)){var dc=g.GetHdc();PrintWindow(h,dc,3);g.ReleaseHdc(dc);b.Save(p);}}
}
'@
[L]::SetProcessDPIAware() | Out-Null
$Exe = (Resolve-Path $Exe).Path
$home8 = Join-Path $env:TEMP ("fz_live_" + [char]0xF1 + [char]0x3A9 + "_" + $PID)
New-Item -ItemType Directory -Force $home8, $Shots | Out-Null
$env:FROMZERO_HOME = $home8
[IO.File]::WriteAllText((Join-Path $home8 'settings.ini'), "FROMZERO-SETTINGS 1`nlang=1`n")  # checks expect English
$script:fails = 0
function Check($name, $ok) {
    if ($ok) { "PASS  $name"; return }
    "FAIL  $name  [title '$([L]::Txt($h))', dialog '$([L]::Txt([L]::Find($p.Id, '#32770', $null)))', files: $((Get-ChildItem $home8 -Recurse -File).Name -join ', ')]"
    $script:fails++
    if ($p.HasExited) { throw "application exited unexpectedly (code $($p.ExitCode))" }
}
function Start-App($arg) {
    $script:p = if ($arg) { Start-Process $Exe -ArgumentList "`"$arg`"" -PassThru } else { Start-Process $Exe -PassThru }
    $null = $p.Handle
    $script:h = [L]::Wait($p.Id, 'FromZeroWindow', $null); Start-Sleep -Milliseconds 800
}
function Dlg { [L]::Wait($p.Id, '#32770', $null) }
function Title { [L]::Txt($h) }
function Close-App { [L]::Post($h, 0x10, 0); ($p.WaitForExit(5000)) -and $p.ExitCode -eq 0 }
$CTRL = 0x11; $SHIFT = 0x10
try {
    Start-App
    Check 'window created' ($h -ne [IntPtr]::Zero)
    Check 'per-monitor v2 DPI awareness' ([L]::PerMonitorV2($h))
    Start-Sleep 2; [L]::Post($h, 0x100, 0x33)
    Check 'new program' ((Title) -eq 'untitled - FROM ZERO')
    $proj = Join-Path $home8 'projects'

    # Native Save dialog with a Unicode name and the default extension.
    $name = "caf$([char]0xE9)_$([char]0x3A9)"
    Check 'Ctrl+S chord delivered' ([L]::Chord($h, $CTRL, 0x53))
    $d = Dlg; Check 'native Save dialog opens' ($d -ne [IntPtr]::Zero)
    [L]::SetFile($d, (Join-Path $proj $name))
    $saved = Join-Path $proj "$name.fzproj"
    Check 'Save writes Unicode .fzproj' ((Test-Path $saved) -and (Title) -eq "$name - FROM ZERO")

    # Ctrl+Shift+S, second filter.
    Check 'Ctrl+Shift+S chord delivered' ([L]::Chord($h, $CTRL, $SHIFT, 0x53))
    $d = Dlg; Check 'Ctrl+Shift+S opens Save As' ($d -ne [IntPtr]::Zero)
    [L]::Filter($d, 1, '*.fzproj'); [L]::SetFile($d, (Join-Path $proj 'second'))
    Check 'Save As honours .z8asm filter' (Test-Path (Join-Path $proj 'second.z8asm'))

    # Export dialog, each format.
    $exts = '.z8bin', '.bin', '.lst'
    for ($i = 0; $i -lt 3; $i++) {
        [L]::Chord($h, $CTRL, 0x45) | Out-Null
        $d = Dlg; Check "Export dialog opens ($($exts[$i]))" ($d -ne [IntPtr]::Zero)
        if ($i) { [L]::Filter($d, $i, '*.z8bin') }
        [L]::SetFile($d, (Join-Path $proj "exp$i"))
        Check "export $($exts[$i])" (Test-Path (Join-Path $proj "exp$i$($exts[$i])"))
    }
    [L]::Chord($h, $CTRL, 0x45) | Out-Null
    [L]::Post((Dlg), 0x111, 2); Start-Sleep -Milliseconds 500
    Check 'cancelled export leaves app usable' (([L]::Find($p.Id, '#32770', $null) -eq [IntPtr]::Zero) -and (Title) -eq 'second - FROM ZERO')

    # Drag and drop.
    [L]::Drop($h, $saved); Check 'drop Unicode .fzproj' ((Title) -eq "$name - FROM ZERO")
    [L]::Drop($h, (Join-Path $proj 'exp0.z8bin')); Check 'drop .z8bin' ((Title) -eq 'exp0.z8bin - FROM ZERO')
    [L]::Drop($h, $proj); $d = Dlg; Check 'dropping a folder shows an error' ($d -ne [IntPtr]::Zero); [L]::Post($d, 0x10, 0)
    for ($i = 0; $i -lt 30 -and [L]::Find($p.Id, '#32770', $null) -ne [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100 }
    Start-Sleep -Milliseconds 500
    [L]::Cap($h, "$Shots\dropped.png")

    # F8 / F6 on an endless program.
    $loop = Join-Path $proj 'loop.z8asm'; [IO.File]::WriteAllText($loop, "l: INC A`nOUT A, LED`nWAIT 1`nJMP l`n")
    [L]::Drop($h, $loop)
    [L]::Chord($h, 0x77) | Out-Null; Start-Sleep -Milliseconds 500; [L]::Cap($h, "$Shots\f8_running.png")
    [L]::Chord($h, 0x75) | Out-Null; Start-Sleep 2; [L]::Cap($h, "$Shots\f6_paused_a.png"); Start-Sleep -Milliseconds 600; [L]::Cap($h, "$Shots\f6_paused_b.png")
    $hash = { param($n) (Get-FileHash "$Shots\$n.png").Hash }
    Check 'F8 runs and F6 pauses (frames)' ((& $hash 'f8_running') -ne (& $hash 'f6_paused_a') -and (& $hash 'f6_paused_a') -eq (& $hash 'f6_paused_b'))

    # Files panel and OPEN FOLDER.
    [L]::ShowWindow($h, 9) | Out-Null
    $s = [L]::GetDpiForWindow($h) / 96.0
    [L]::MoveWindow($h, 0, 0, [int](1300 * $s), [int](800 * $s), $true) | Out-Null; Start-Sleep -Milliseconds 400
    $r = New-Object L+R; [L]::GetClientRect($h, [ref]$r) | Out-Null
    [L]::Click($h, [int](115 * $s), [int](65 * $s))
    [L]::Chord($h, $CTRL, 0x09) | Out-Null
    [L]::Cap($h, "$Shots\files.png")
    if ($Visible) {
        $before = [L]::Find(0, 'CabinetWClass', 'projects')
        [L]::Click($h, [int](115 * $s), [int]($r.b - 48 * $s))
        $ex = [L]::Wait(0, 'CabinetWClass', 'projects')
        Check 'OPEN FOLDER opens Explorer' ($before -eq [IntPtr]::Zero -and $ex -ne [IntPtr]::Zero)
        if ($ex -ne [IntPtr]::Zero -and $before -eq [IntPtr]::Zero) { [L]::Post($ex, 0x10, 0) }
    } else { 'SKIP  OPEN FOLDER (needs -Visible)' }

    # Resizing and DPI change.
    $g0 = [L]::GetGuiResources($p.Handle, 0)
    for ($i = 0; $i -lt 20; $i++) { [L]::MoveWindow($h, 0, 0, 1300 + ($i % 5) * 60, 820 + ($i % 3) * 40, $true) | Out-Null; Start-Sleep -Milliseconds 40 }
    [L]::ShowWindow($h, 6) | Out-Null; Start-Sleep -Milliseconds 300; [L]::ShowWindow($h, 9) | Out-Null; Start-Sleep -Milliseconds 300
    $dpi = [L]::GetDpiForWindow($h)
    [L]::Dpi($p.Id, $h, 96, 1100, 720); [L]::Cap($h, "$Shots\dpi96.png")
    [L]::Dpi($p.Id, $h, 144, 1600, 1040); [L]::Cap($h, "$Shots\dpi144.png")
    [L]::Dpi($p.Id, $h, $dpi, 1500, 950)
    Check 'GDI objects stable across resize and DPI changes' ([L]::GetGuiResources($p.Handle, 0) -le $g0 + 1)

    # Shutdown with unsaved changes: cancel, then discard.
    [L]::Post($h, 0x100, 0x1B)
    [L]::Chord($h, $CTRL, 0x31) | Out-Null   # back to the editor
    [L]::Chord($h, 0x41) | Out-Null
    Check 'edit marks document dirty' ((Title) -like '*`**')
    [L]::Post($h, 0x10, 0); [L]::Post((Dlg), 0x111, 2); Start-Sleep -Milliseconds 300
    Check 'cancel keeps app open' (-not $p.HasExited)
    [L]::Chord($h, $CTRL, 0x42) | Out-Null   # hide sidebar to create a setting
    [L]::Post($h, 0x10, 0); [L]::Post((Dlg), 0x111, 7)
    Check 'discard exits cleanly' ($p.WaitForExit(5000) -and $p.ExitCode -eq 0)
    $cfg = Join-Path $home8 'settings.ini'
    Check 'settings persisted' ((Test-Path $cfg) -and ((Get-Content $cfg) -contains 'show_side=0'))

    [IO.File]::WriteAllBytes($cfg, [byte[]](0xFF, 0, 0x13, 0x37))
    Start-App $saved
    Check 'starts with corrupt settings and Unicode argument' ((Title) -eq "$name - FROM ZERO")
    Check 'clean exit' (Close-App)
} catch { "ERROR $_"; $script:fails++ } finally {
    if ($p -and -not $p.HasExited) { Stop-Process $p -Force }
    Remove-Item Env:FROMZERO_HOME
    Remove-Item -Recurse -Force $home8 -ErrorAction SilentlyContinue
}
if ($fails) { "$fails live checks failed"; exit 1 } else { 'All live checks passed' }
