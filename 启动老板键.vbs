' Launch boss key silently from the folder containing this script.
' Python is located automatically: script folder -> venv -> PATH -> common installs -> registry.
' ASCII-only source, so it works under any Windows ANSI code page.
Option Explicit

Dim shell, fso, folder, scriptFile, pythonPath, command

Set shell = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")

folder = fso.GetParentFolderName(WScript.ScriptFullName)
scriptFile = folder & "\boss_key.py"

If Not fso.FileExists(scriptFile) Then
    MsgBox "boss_key.py not found next to this script.", 48, "Boss Key - Start"
    WScript.Quit 1
End If

pythonPath = FindPython()

If pythonPath = "" Then
    MsgBox "Python was not found." & vbCrLf & vbCrLf & _
           "Install Python 3 (https://www.python.org/) or put pythonw.exe in this folder.", _
           48, "Boss Key - Start"
    WScript.Quit 1
End If

command = """" & pythonPath & """ """ & scriptFile & """"
shell.Run command, 0, False

' Prefer pythonw.exe (no console window); fall back to python.exe.
Function FindPython()
    Dim exeName, foundPath
    For Each exeName In Array("pythonw.exe", "python.exe")
        foundPath = SearchFor(exeName)
        If foundPath <> "" Then
            FindPython = foundPath
            Exit Function
        End If
    Next
    FindPython = ""
End Function

Function SearchFor(exeName)
    Dim paths, p, foundPath

    ' 1. Next to the script and in local virtual environments
    paths = Array(folder & "\" & exeName, _
                  folder & "\.venv\Scripts\" & exeName, _
                  folder & "\venv\Scripts\" & exeName)
    For Each p In paths
        If fso.FileExists(p) Then
            SearchFor = p
            Exit Function
        End If
    Next

    ' 2. PATH
    foundPath = FromPath(exeName)
    If foundPath <> "" Then
        SearchFor = foundPath
        Exit Function
    End If

    ' 3. Common installation directories
    foundPath = FromCommonFolders(exeName)
    If foundPath <> "" Then
        SearchFor = foundPath
        Exit Function
    End If

    ' 4. Python registry entries
    foundPath = FromRegistry(exeName)
    If foundPath <> "" Then
        SearchFor = foundPath
        Exit Function
    End If

    SearchFor = ""
End Function

Function FromPath(exeName)
    Dim runner, line, p
    On Error Resume Next
    Set runner = shell.Exec("cmd /c where " & exeName)
    If Err.Number <> 0 Then
        Err.Clear
        FromPath = ""
        Exit Function
    End If
    Do While Not runner.StdOut.AtEndOfStream
        line = Trim(runner.StdOut.ReadLine)
        p = line
        If InStr(1, p, "WindowsApps", vbTextCompare) = 0 Then
            If fso.FileExists(p) Then
                FromPath = p
                On Error GoTo 0
                Exit Function
            End If
        End If
    Loop
    On Error GoTo 0
    FromPath = ""
End Function

Function FromCommonFolders(exeName)
    Dim roots, root, subFolder, p, localAppData, programFiles
    localAppData = shell.ExpandEnvironmentStrings("%LOCALAPPDATA%")
    programFiles = shell.ExpandEnvironmentStrings("%ProgramFiles%")

    roots = Array(localAppData & "\Programs\Python", _
                  programFiles & "\Python", _
                  programFiles & " (x86)\Python")

    For Each root In roots
        If fso.FolderExists(root) Then
            For Each subFolder In fso.GetFolder(root).SubFolders
                p = subFolder.Path & "\" & exeName
                If fso.FileExists(p) Then
                    FromCommonFolders = p
                    Exit Function
                End If
                p = subFolder.Path & "\Scripts\" & exeName
                If fso.FileExists(p) Then
                    FromCommonFolders = p
                    Exit Function
                End If
            Next
        End If
    Next

    ' Unversioned installs such as C:\Program Files\Python313
    For Each root In Array(localAppData & "\Programs\Python", programFiles)
        If fso.FolderExists(root) Then
            For Each subFolder In fso.GetFolder(root).SubFolders
                If Left(subFolder.Name, 6) = "Python" Then
                    p = subFolder.Path & "\" & exeName
                    If fso.FileExists(p) Then
                        FromCommonFolders = p
                        Exit Function
                    End If
                End If
            Next
        End If
    Next

    FromCommonFolders = ""
End Function

Function FromRegistry(exeName)
    Dim versions, ver, baseKeys, baseKey, installPath, p
    versions = Array("3.14", "3.13", "3.12", "3.11", "3.10", "3.9", "3.8")
    baseKeys = Array("HKCU\Software\Python\PythonCore\", _
                     "HKLM\Software\Python\PythonCore\", _
                     "HKLM\Software\WOW6432Node\Python\PythonCore\")

    For Each ver In versions
        For Each baseKey In baseKeys
            installPath = RegReadSafe(baseKey & ver & "\InstallPath")
            If installPath <> "" Then
                p = installPath & "\" & exeName
                If fso.FileExists(p) Then
                    FromRegistry = p
                    Exit Function
                End If
                p = installPath & "\Scripts\" & exeName
                If fso.FileExists(p) Then
                    FromRegistry = p
                    Exit Function
                End If
            End If
        Next
    Next
    FromRegistry = ""
End Function

Function RegReadSafe(keyName)
    On Error Resume Next
    RegReadSafe = shell.RegRead(keyName)
    If Err.Number <> 0 Then
        Err.Clear
        RegReadSafe = ""
    End If
    On Error GoTo 0
End Function
