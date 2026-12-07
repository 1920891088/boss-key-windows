' Enable auto-start for Boss Key.
' Creates a shortcut in the Startup folder pointing to the start script.
' ASCII-only source, so it works under any Windows ANSI code page.
Set shell = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")

folder = fso.GetParentFolderName(WScript.ScriptFullName)
startupFolder = shell.SpecialFolders("Startup")

' The start script name is built from Unicode code points
startName = ChrW(21551) & ChrW(21160) & ChrW(32769) & ChrW(26495) & ChrW(38190) & ".vbs"
target = folder & "\" & startName
linkPath = startupFolder & "\BossKey.lnk"

If Not fso.FileExists(target) Then
    MsgBox "Start script not found: " & target, 48, "Boss Key - Enable Auto-start"
    WScript.Quit 1
End If

Set shortcut = shell.CreateShortcut(linkPath)
shortcut.TargetPath = target
shortcut.WorkingDirectory = folder
shortcut.Description = "Boss Key: Alt+W hide, Alt+E restore"
shortcut.Save

MsgBox "Auto-start enabled." & vbCrLf & vbCrLf & _
       "Shortcut: " & linkPath & vbCrLf & _
       "Boss Key will run automatically at next sign-in.", 64, "Boss Key - Enable Auto-start"
