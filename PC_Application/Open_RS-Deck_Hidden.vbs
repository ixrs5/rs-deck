Option Explicit
Dim fso, shell, folder, launcher
Set fso = CreateObject("Scripting.FileSystemObject")
Set shell = CreateObject("WScript.Shell")
folder = fso.GetParentFolderName(WScript.ScriptFullName)
launcher = fso.BuildPath(folder, "run_rs_deck.bat")
If Not fso.FileExists(launcher) Then
  MsgBox "Could not find run_rs_deck.bat in the PC_Application folder.", vbExclamation, "RS-Deck"
  WScript.Quit 1
End If
shell.CurrentDirectory = folder
shell.Run """" & launcher & """", 0, False
