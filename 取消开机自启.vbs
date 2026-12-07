' Disable auto-start for Boss Key by removing the Startup folder shortcut.
' ASCII-only source, so it works under any Windows ANSI code page.
Set shell = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")

startupFolder = shell.SpecialFolders("Startup")
linkPath = startupFolder & "\BossKey.lnk"

If fso.FileExists(linkPath) Then
    fso.DeleteFile linkPath, True
    MsgBox "Auto-start disabled.", 64, "Boss Key - Disable Auto-start"
Else
    MsgBox "Auto-start was not enabled.", 48, "Boss Key - Disable Auto-start"
End If
