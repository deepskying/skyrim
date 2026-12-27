Scriptname CSClawBridge Hidden

Function Listen(Actor listener, Actor speaker, Int face) Global
    If listener && speaker && listener.Is3DLoaded() && !listener.IsInCombat() && !listener.IsDead()
        GlobalVariable owner=Game.GetFormFromFile(0x800,"CompanionCore.esm") as GlobalVariable
        If owner
            If owner.GetValue()==0
                CompanionCore.React(listener,face,17)
                listener.SetLookAt(speaker)
            EndIf
        EndIf
    EndIf
EndFunction

Function Relax(Actor listener) Global
    CompanionCore.Reset(listener,listener,None)
EndFunction

Function Invite(Actor speaker, Topic line) Global
    If speaker && line && !speaker.IsInCombat() && !Game.GetPlayer().IsInCombat() && !Utility.IsInMenuMode()
        speaker.Say(line)
    EndIf
EndFunction

Function Warn(Actor speaker, Topic line) Global
    If speaker && line && Game.GetPlayer().IsInCombat() && !speaker.IsDead() && !speaker.IsBleedingOut() && !Utility.IsInMenuMode()
        speaker.Say(line)
    EndIf
EndFunction
