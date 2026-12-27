Scriptname CSClawBridge Hidden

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
