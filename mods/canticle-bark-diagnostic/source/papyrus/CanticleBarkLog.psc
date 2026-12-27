Scriptname CanticleBarkLog Hidden

Bool Function Write(String text) Global
    String line = "v0.2.0 t=" + Utility.GetCurrentRealTime() + " " + text
    Debug.OpenUserLog("CanticleBarkDiagnostic")
    Debug.TraceUser("CanticleBarkDiagnostic", line)
    ; PapyrusUtil writes relative to the game root, without Papyrus log settings.
    Bool written = MiscUtil.WriteToFile("CanticleBarkDiagnostic.log", line + "\n", True, True)
    If !written
        MiscUtil.PrintConsole("Canticle diagnostic LOG_WRITE_FAILED: " + line)
        Debug.Notification("Canticle diagnostic: independent log write failed")
    EndIf
    Return written
EndFunction
