Scriptname SN01Voice Hidden

Function Invite(Actor speaker, Topic line) Global
    If speaker && line && !speaker.IsInCombat() && !Game.GetPlayer().IsInCombat() && !Utility.IsInMenuMode()
        speaker.Say(line)
    EndIf
EndFunction

; Only touch new objectives. The stock fragments own 30, 40, and the handoff.
Function Goal(Quest journal, int number, bool show, bool done) Global
    If journal.IsObjectiveCompleted(number)
        Return
    EndIf
    bool visible = journal.IsObjectiveDisplayed(number)
    If show && !visible
        journal.SetObjectiveDisplayed(number)
        visible = true
    EndIf
    If visible
        If done
            journal.SetObjectiveCompleted(number)
        ElseIf !show
            journal.SetObjectiveDisplayed(number, false)
        EndIf
    EndIf
EndFunction

Function JournalUpdate(Quest journal, int stageID, int flags, Book orders) Global
    If !journal || !journal.IsRunning() || journal.GetCurrentStageID() != stageID || stageID < 10 || stageID >= 200
        Return
    EndIf
    bool readNote = (flags % 2) == 1
    bool solved = ((flags / 2) % 2) == 1
    bool agreed = ((flags / 4) % 2) == 1
    Goal(journal, 10, stageID < 15, stageID >= 15)
    Goal(journal, 15, stageID >= 15 && stageID < 17, stageID >= 17)
    If orders && stageID >= 15 && stageID < 20 && !readNote && !journal.IsObjectiveCompleted(16)
        ; Existing saves may already have filled the alias before it acquired inventory.
        Actor player = Game.GetPlayer()
        ReferenceAlias guardAlias = journal.GetAlias(15) as ReferenceAlias
        ObjectReference guard
        If guardAlias
            guard = guardAlias.GetReference()
        EndIf
        bool reachable = guard && !guard.IsDisabled()
        If player.GetItemCount(orders) == 0 && reachable && guard.GetItemCount(orders) == 0
            guard.AddItem(orders, 1, true)
        EndIf
        ; A cleaned-up corpse or a failed inventory write must not strand the objective.
        If (!reachable || guard.GetItemCount(orders) == 0) && player.GetItemCount(orders) == 0
            player.AddItem(orders, 1, false)
        EndIf
        bool available = player.GetItemCount(orders) > 0 || (reachable && guard.GetItemCount(orders) > 0)
        Goal(journal, 16, available, false)
    ElseIf readNote || stageID >= 20
        Goal(journal, 16, false, readNote)
    EndIf
    Goal(journal, 17, stageID >= 17 && stageID < 19, stageID >= 19)
    Goal(journal, 19, stageID == 19, stageID >= 20)
    If stageID < 20
        Return
    EndIf
    Goal(journal, 41, !solved && !agreed, solved || agreed)
    Goal(journal, 42, solved, agreed)
    ; Personal questions enter the journal only when actually explored.
    int number = 51
    int choices = flags / 8
    While number <= 56
        bool answered = (choices % 2) == 1
        If answered || number == 56
            Goal(journal, number, answered || (number == 56 && readNote && !agreed), answered)
        EndIf
        choices = choices / 2
        number += 1
    EndWhile
EndFunction

Function HomeUpdate(Quest journal, int stageID, int flags) Global
    If !journal || !journal.IsRunning() || journal.GetCurrentStageID() != stageID
        Return
    EndIf
    bool hall = ((flags / 4) % 2) == 1 || stageID >= 20
    bool island = ((flags / 2) % 2) == 1 || hall
    bool coast = (flags % 2) == 1 || island
    Goal(journal, 11, !coast, coast)
    Goal(journal, 12, coast && !island, island)
    Goal(journal, 13, island && !hall, hall)
    Goal(journal, 14, hall && stageID < 20, stageID >= 20)
    Goal(journal, 15, stageID == 20, stageID > 20)
    int i = 21
    int answers = flags / 8
    While i <= 23
        If (answers % 2) == 1
            Goal(journal, i, true, true)
        EndIf
        i += 1
        answers = answers / 2
    EndWhile
EndFunction
