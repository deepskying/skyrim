Scriptname DLC1VQ06BarkScript extends ObjectReference

Quest Property DLC1VQ06 Auto
DLC1VQ06QuestScript Property myQuestScript Auto Hidden

Event OnContainerChanged(ObjectReference akNewContainer, ObjectReference akOldContainer)
    If akNewContainer == Game.GetPlayer()
        Debug.OpenUserLog("CanticleBarkDiagnostic")
        CanticleBarkLog.Write("BARK_CONTAINER ref=" + Self + " quest=" + DLC1VQ06)
        myQuestScript = DLC1VQ06 as DLC1VQ06QuestScript
        If myQuestScript == None
            CanticleBarkLog.Write("ERROR bark quest script cast failed")
            Return
        EndIf
        CanticleBarkLog.Write("GIVE_BARK_BEFORE stage=" + DLC1VQ06.GetStage() + " barkGiven=" + myQuestScript.barkGiven)
        myQuestScript.GiveBark()
        CanticleBarkLog.Write("GIVE_BARK_AFTER stage=" + DLC1VQ06.GetStage() + " barkGiven=" + myQuestScript.barkGiven)
    EndIf
EndEvent
