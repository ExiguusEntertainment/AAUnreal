param(
    [Parameter(Mandatory)][ValidateNotNullOrEmpty()][string]$Path
)
$ErrorActionPreference = 'Stop'
if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw 'Windows Restart Manager is available only on Windows.'
}
$resolved = (Resolve-Path -LiteralPath $Path -ErrorAction Stop).ProviderPath
if (-not [IO.File]::Exists($resolved)) { throw 'Pass an explicit existing file path, not a directory.' }

# Registering and listing resources only queries Restart Manager. This script
# deliberately declares neither RmShutdown nor RmRestart and changes no files.
if (-not ('AAReadOnlyFileLocks.RestartManager' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
namespace AAReadOnlyFileLocks {
    public sealed class Holder {
        public int pid;
        public string process_name;
    }
    public static class RestartManager {
        [StructLayout(LayoutKind.Sequential)]
        private struct UniqueProcess {
            public int ProcessId;
            public System.Runtime.InteropServices.ComTypes.FILETIME StartTime;
        }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        private struct ProcessInfo {
            public UniqueProcess Process;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string AppName;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 64)] public string ServiceName;
            public int ApplicationType;
            public uint AppStatus;
            public uint TerminalSessionId;
            [MarshalAs(UnmanagedType.Bool)] public bool Restartable;
        }
        [DllImport("rstrtmgr.dll", CharSet = CharSet.Unicode)]
        private static extern int RmStartSession(out uint session, uint flags, StringBuilder key);
        [DllImport("rstrtmgr.dll", CharSet = CharSet.Unicode)]
        private static extern int RmRegisterResources(uint session, uint fileCount,
            [In, MarshalAs(UnmanagedType.LPArray, ArraySubType = UnmanagedType.LPWStr)] string[] files,
            uint appCount, IntPtr apps, uint serviceCount, IntPtr services);
        [DllImport("rstrtmgr.dll", CharSet = CharSet.Unicode)]
        private static extern int RmGetList(uint session, out uint needed, ref uint count,
            [In, Out] ProcessInfo[] processes, ref uint rebootReasons);
        [DllImport("rstrtmgr.dll")]
        private static extern int RmEndSession(uint session);
        public static Holder[] Find(string path) {
            uint session;
            int error = RmStartSession(out session, 0, new StringBuilder(33));
            if (error != 0) throw new Win32Exception(error, "RmStartSession failed");
            try {
                error = RmRegisterResources(session, 1, new string[] {path}, 0, IntPtr.Zero, 0, IntPtr.Zero);
                if (error != 0) throw new Win32Exception(error, "RmRegisterResources failed");
                uint count = 0, needed = 0, reasons = 0;
                ProcessInfo[] processes = null;
                for (int attempt = 0; attempt < 8; ++attempt) {
                    error = RmGetList(session, out needed, ref count, processes, ref reasons);
                    if (error == 0) {
                        var holders = new Holder[count];
                        for (int index = 0; index < count; ++index) {
                            string name = processes[index].AppName;
                            try { using (var process = Process.GetProcessById(processes[index].Process.ProcessId)) {
                                name = process.ProcessName;
                            }} catch (ArgumentException) {} catch (InvalidOperationException) {}
                            holders[index] = new Holder {pid = processes[index].Process.ProcessId, process_name = name};
                        }
                        return holders;
                    }
                    if (error != 234) throw new Win32Exception(error, "RmGetList failed");
                    count = needed;
                    processes = new ProcessInfo[count];
                }
                throw new InvalidOperationException("Restart Manager process list kept changing; run the read-only query again.");
            } finally { RmEndSession(session); }
        }
    }
}
'@
}
$holders = @([AAReadOnlyFileLocks.RestartManager]::Find($resolved) |
    Sort-Object pid -Unique | ForEach-Object {
        [ordered]@{pid = $_.pid; process_name = $_.process_name}
    })
[ordered]@{
    schema = 1
    path = $resolved
    queried_utc = [DateTime]::UtcNow.ToString('o')
    method = 'Windows Restart Manager resource query'
    read_only = $true
    holders = $holders
    note = 'A momentary snapshot of processes reported by Restart Manager; an empty list does not exclude transient or kernel-driver interference.'
} | ConvertTo-Json -Depth 5
