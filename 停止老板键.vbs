' Stop boss key. Prefer Ctrl+Alt+Q so hidden windows are restored.
Set shell = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")
folder = fso.GetParentFolderName(WScript.ScriptFullName)
pidFile = folder & "\boss_key.pid"

If fso.FileExists(pidFile) Then
    Set handle = fso.OpenTextFile(pidFile, 1)
    pid = Trim(handle.ReadLine)
    handle.Close
    If IsNumeric(pid) Then
        shell.Run "taskkill /PID " & pid & " /F", 0, True
    End If
End If
