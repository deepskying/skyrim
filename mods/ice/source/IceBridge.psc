Scriptname BS00Bridge Hidden

Function Trade(Actor speaker) Global
    If speaker && !speaker.IsInCombat()
        speaker.OpenInventory(true)
    EndIf
EndFunction

Function Favor(Actor speaker) Global
    If speaker && speaker.IsPlayerTeammate() && !speaker.IsInCombat()
        speaker.SetPlayerTeammate(true, true)
        speaker.SetDoingFavor()
    EndIf
EndFunction

Function React(Actor speaker, Topic line) Global
    If speaker && line && !speaker.IsDead() && !speaker.IsBleedingOut() && !Utility.IsInMenuMode()
        speaker.Say(line)
    EndIf
EndFunction

; Called once after the invitation. Normal activation keeps dialogue packages and the player's exit intact.
Function FamilyTalk(Actor speaker) Global
    Actor player = Game.GetPlayer()
    If !speaker || speaker.IsDead() || speaker.IsInCombat() || speaker.IsBleedingOut() || speaker.IsInDialogueWithPlayer()
        Return
    EndIf
    If player.IsSneaking() || player.IsWeaponDrawn() || player.IsInCombat() || player.IsOnMount() || Utility.IsInMenuMode()
        Return
    EndIf
    If speaker.GetDistance(player) <= 300.0 && speaker.HasLOS(player) && !speaker.GetCurrentScene() && !player.GetCurrentScene()
        speaker.Activate(player)
    EndIf
EndFunction

Function Invite(Actor speaker, Topic line) Global
    If speaker && line && !speaker.IsInCombat() && !Game.GetPlayer().IsInCombat() && !Utility.IsInMenuMode()
        speaker.Say(line)
    EndIf
EndFunction

Function Arrive(Actor speaker, ObjectReference marker) Global
    If speaker && marker && !speaker.IsPlayerTeammate() && !speaker.IsInCombat()
        ; Offset from Durak's fixed patrol marker, not the actor. Face the incoming road.
        ; DLC1HunterHQWorld, navmesh 013185, triangle 212, ground Z about -3405.
        speaker.MoveTo(marker, -797.0, -351.0, 17.0, false)
        speaker.SetAngle(0.0, 0.0, 225.0)
        speaker.EvaluatePackage()
    EndIf
EndFunction

Function Travel(Actor speaker, Bool follow) Global
    If speaker
        speaker.SetPlayerTeammate(follow, true)
        speaker.EvaluatePackage()
    EndIf
EndFunction

Function Journal(Quest story, Int old, Int target) Global
    If story && !story.IsRunning() && !story.IsCompleted()
        story.Start()
    EndIf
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

; Start only when both actors are available. Never force-stop Dawnguard scenes.
Function BeginScene(Scene sequence, Actor ice, Actor serana) Global
    If !sequence || sequence.IsPlaying() || !ice || ice.IsInCombat() || Game.GetPlayer().IsInCombat() || Utility.IsInMenuMode()
        Return
    EndIf
    Quest owner = sequence.GetOwningQuest()
    If !owner.IsRunning()
        If !owner.Start()
            Return
        EndIf
    EndIf
    If ice.GetCurrentScene() || (serana && (serana.GetCurrentScene() || serana.IsInCombat())) || Game.GetPlayer().IsInCombat() || Utility.IsInMenuMode()
        Return
    EndIf
    sequence.Start()
EndFunction

Function EndScene(Scene sequence) Global
    If sequence && sequence.IsPlaying()
        sequence.Stop()
    EndIf
EndFunction
