' Launch boss key silently from the folder containing this script
Set shell = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")
folder = fso.GetParentFolderName(WScript.ScriptFullName)
pythonw = "C:\Users\admin\.workbuddy\binaries\python\versions\3.13.12\pythonw.exe"
script  = folder & "\boss_key.py"
command = """" & pythonw & """ """ & script & """"
shell.Run command, 0, False
