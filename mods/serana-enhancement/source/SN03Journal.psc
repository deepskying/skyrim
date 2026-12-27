Scriptname SN03Journal Hidden

Quest Function Chapter() Global
    Return Game.GetFormFromFile(0x803, "SeranaNocturne.esp") as Quest
EndFunction

int Function OriginalID(int number) Global
    Return number % 100
EndFunction

Function BindTarget(Quest sourceQuest, Quest journal, int offset, int index) Global
    ReferenceAlias src = sourceQuest.GetAlias(index) as ReferenceAlias
    ReferenceAlias dest = journal.GetAlias(index + offset) as ReferenceAlias
    If src && dest
        ObjectReference target = src.GetReference()
        If target && dest.GetReference() != target
            dest.ForceRefTo(target)
        EndIf
    EndIf
EndFunction

Function SetObjectiveDisplayed(Quest sourceQuest, int number) Global
    Quest journal = Chapter()
    ; A save already in the middle of a chapter keeps using its original objectives.
    If journal && number == 20 && !journal.IsRunning() && !journal.IsCompleted()
        journal.Start()
        journal.SetActive()
    EndIf
    If !journal || !journal.IsRunning()
        sourceQuest.SetObjectiveDisplayed(OriginalID(number))
        Return
    EndIf
    If number == 20 || number == 60
        BindTarget(sourceQuest, journal, 0, 0)
    ElseIf number == 30
        BindTarget(sourceQuest, journal, 0, 3)
    ElseIf number == 40 || number == 47
        BindTarget(sourceQuest, journal, 0, 4)
    ElseIf number == 45
        BindTarget(sourceQuest, journal, 0, 17)
    ElseIf number == 50
        BindTarget(sourceQuest, journal, 0, 5)
    ElseIf number == 105 || number == 115 || number == 150
        BindTarget(sourceQuest, journal, 100, 19)
    ElseIf number == 110
        BindTarget(sourceQuest, journal, 100, 1)
    ElseIf number == 125
        BindTarget(sourceQuest, journal, 100, 17)
    ElseIf number == 127
        BindTarget(sourceQuest, journal, 100, 5)
    ElseIf number == 130
        BindTarget(sourceQuest, journal, 100, 21)
    ElseIf number == 135
        BindTarget(sourceQuest, journal, 100, 28)
    ElseIf number == 141
        BindTarget(sourceQuest, journal, 100, 36)
        BindTarget(sourceQuest, journal, 100, 35)
    ElseIf number == 140 || number == 142 || number == 145 || number == 160
        BindTarget(sourceQuest, journal, 100, 3)
    EndIf
    If number == 20 || number == 30 || number == 60 || number == 105 || number == 110 || number == 115 || number == 120 || number == 130 || number == 132 || number == 135 || number == 140 || number == 145 || number == 150 || number == 160
        If journal.GetCurrentStageID() < number
            journal.SetStage(number)
        EndIf
    EndIf
    journal.SetObjectiveDisplayed(number)
EndFunction

Function SetObjectiveCompleted(Quest sourceQuest, int number) Global
    Quest journal = Chapter()
    If journal && journal.IsRunning()
        journal.SetObjectiveCompleted(number)
    Else
        sourceQuest.SetObjectiveCompleted(OriginalID(number))
    EndIf
EndFunction

bool Function IsObjectiveDisplayed(Quest sourceQuest, int number) Global
    Quest journal = Chapter()
    If journal && journal.IsRunning()
        Return journal.IsObjectiveDisplayed(number)
    EndIf
    Return sourceQuest.IsObjectiveDisplayed(OriginalID(number))
EndFunction

Function Recruited(Quest sourceQuest) Global
    Quest journal = Chapter()
    If !journal || !journal.IsRunning()
        sourceQuest.CompleteAllObjectives()
        Return
    EndIf
    int i = 20
    While i <= 60
        If i == 20 || i == 30 || i == 40 || i == 45 || i == 47 || i == 50 || i == 60
            If journal.IsObjectiveDisplayed(i)
                journal.SetObjectiveCompleted(i)
            EndIf
        EndIf
        i += 1
    EndWhile
EndFunction

Function Finish() Global
    Quest journal = Chapter()
    If journal && journal.IsRunning()
        journal.CompleteAllObjectives()
        journal.SetStage(200)
        journal.Stop()
    EndIf
EndFunction

Function Conversations(Quest journal, int stageID, int answers) Global
    If !journal || !journal.IsRunning() || journal.IsCompleted()
        Return
    EndIf
    int i = 170
    While i <= 174
        If (answers % 2) == 1
            SN01Voice.Goal(journal, i, true, true)
        EndIf
        i += 1
        answers = answers / 2
    EndWhile
    If stageID == 100 && journal.IsRunning()
        SN01Voice.Goal(journal, 175, true, false)
    EndIf
EndFunction
