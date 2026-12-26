Scriptname BS00Bridge Hidden

Function Invite(Actor speaker, Topic line) Global
    If speaker && line && !speaker.IsInCombat() && !Game.GetPlayer().IsInCombat() && !Utility.IsInMenuMode()
        speaker.Say(line)
    EndIf
EndFunction

Function Arrive(Actor speaker, ObjectReference marker) Global
    If speaker && marker && !speaker.IsPlayerTeammate() && !speaker.IsInCombat()
        speaker.MoveTo(marker, 96.0, 0.0, 10.0)
        speaker.EvaluatePackage()
    EndIf
EndFunction

Function Travel(Actor speaker, Bool follow) Global
    If speaker
        speaker.SetPlayerTeammate(follow, false)
        speaker.EvaluatePackage()
    EndIf
EndFunction

Function Journal(Quest story, Int old, Int target) Global
    If story && story.IsRunning()
        If old > 0 && old < 80
            story.SetObjectiveCompleted(old)
        EndIf
        If target < 80
            story.SetObjectiveDisplayed(target)
            story.SetActive()
        Else
            story.CompleteQuest()
        EndIf
    EndIf
EndFunction
