Scriptname DLC1VQ06AncestorTreeActivator extends ObjectReference

; Keep Bethesda's script identity and properties for existing placed references.
ObjectReference Property myTree Auto
ObjectReference Property myFurniture Auto
String Property ExitEvent = "IdleFurnitureExit" Auto
Quest Property DLC1VQ06 Auto
DLC1VQ06QuestScript Property myQuestScript Auto Hidden
MiscObject Property DLC1CanticleBark Auto
Message Property pDLC1VQ06KnifeMessage Auto
GlobalVariable Property pDLC1VQ06HaveKnife Auto
Int Property TreeNumber Auto

Bool diagnosticBusy = False
Bool exitSeen = False
Bool treeActivationFailed = False
Bool recoveryStarted = False

Function Log(String text)
    CanticleBarkLog.Write("tree=" + TreeNumber + " ref=" + Self + " " + text)
EndFunction

Event OnActivate(ObjectReference activateRef)
    Actor playerRef = Game.GetPlayer()
    If activateRef != playerRef
        Return
    EndIf
    Debug.OpenUserLog("CanticleBarkDiagnostic")
    Log("ACTIVATE busy=" + diagnosticBusy + " quest=" + DLC1VQ06 + " sit=" + playerRef.GetSitState())
    If diagnosticBusy
        Return
    EndIf
    If pDLC1VQ06HaveKnife == None
        Log("ERROR missing knife global")
        Debug.Notification("Canticle diagnostic: missing knife global")
        Return
    EndIf
    If pDLC1VQ06HaveKnife.GetValue() != 1
        Log("NO_KNIFE value=" + pDLC1VQ06HaveKnife.GetValue())
        pDLC1VQ06KnifeMessage.Show()
        Return
    EndIf
    If myFurniture == None || myTree == None || DLC1VQ06 == None
        Log("ERROR missing property furniture=" + myFurniture + " tree=" + myTree + " quest=" + DLC1VQ06)
        Debug.Notification("Canticle diagnostic: missing reference")
        Return
    EndIf
    Log("QUEST_STAGE " + DLC1VQ06.GetStage())
    Log("COMPAT_PLUGIN form=" + Game.GetFormFromFile(0x800, "CanticleBarkBlubboPatch.esp"))

    ; Subscribe before the furniture can emit its exit event.
    UnregisterForUpdate()
    UnregisterForAnimationEvent(playerRef, ExitEvent)
    Bool registered = RegisterForAnimationEvent(playerRef, ExitEvent)
    Log("REGISTER event=" + ExitEvent + " success=" + registered)
    If !registered
        Debug.Notification("Canticle diagnostic: event registration failed")
        Return
    EndIf
    diagnosticBusy = True
    exitSeen = False
    treeActivationFailed = False
    recoveryStarted = False
    ; The normal clip exits at 4.496s. This timer only reports failure.
    RegisterForSingleUpdate(10.0)
    Bool started = myFurniture.Activate(playerRef)
    Log("FURNITURE_ACTIVATE success=" + started + " sit=" + playerRef.GetSitState())
EndEvent

Event OnAnimationEvent(ObjectReference akSource, String asEventName)
    If akSource != Game.GetPlayer() || asEventName != ExitEvent
        Return
    EndIf
    Log("EXIT_EVENT received busy=" + diagnosticBusy + " stage=" + DLC1VQ06.GetStage())
    If !diagnosticBusy || exitSeen
        Return
    EndIf
    exitSeen = True
    UnregisterForAnimationEvent(Game.GetPlayer(), ExitEvent)
    ; Preserve the vanilla tree -> temporary bark -> quest GiveBark flow.
    Log("TREE_BEFORE ref=" + myTree + " disabled=" + myTree.IsDisabled() + " blocked=" + myTree.IsActivationBlocked())
    Bool harvested = myTree.Activate(Game.GetPlayer())
    treeActivationFailed = !harvested
    Log("TREE_ACTIVATE success=" + harvested + " stage=" + DLC1VQ06.GetStage())
    myQuestScript = DLC1VQ06 as DLC1VQ06QuestScript
    If myQuestScript != None
        myQuestScript.TreeHarvested(TreeNumber)
    Else
        Log("ERROR quest script cast failed")
    EndIf
    ; OnContainerChanged may still be queued, so verify after a short delay.
    UnregisterForUpdate()
    RegisterForSingleUpdate(3.0)
EndEvent

Event OnUpdate()
    If !diagnosticBusy
        Return
    EndIf
    Int stage = DLC1VQ06.GetStage()
    Log("VERIFY exitSeen=" + exitSeen + " stage=" + stage + " sit=" + Game.GetPlayer().GetSitState())
    ; A stale native tree binding cannot harvest even if the base record is fixed.
    ; Recover only after the normal harvest failed in the original bark stage.
    If exitSeen && treeActivationFailed && stage == 20 && !recoveryStarted
        recoveryStarted = True
        myQuestScript = DLC1VQ06 as DLC1VQ06QuestScript
        If pDLC1VQ06HaveKnife != None && pDLC1VQ06HaveKnife.GetValue() == 1 && myQuestScript != None
            If myQuestScript.barkGiven == 0 && myQuestScript.DLC1VQ06CanticleBark1.GetReference() != None
                Log("RECOVERY_GIVE_BARK begin barkGiven=" + myQuestScript.barkGiven)
                myQuestScript.GiveBark()
                stage = DLC1VQ06.GetStage()
                Log("RECOVERY_GIVE_BARK end stage=" + stage + " barkGiven=" + myQuestScript.barkGiven)
            Else
                Log("RECOVERY_REFUSED bark already given or real bark alias missing")
            EndIf
        Else
            Log("RECOVERY_REFUSED knife or quest script unavailable")
        EndIf
    EndIf
    If exitSeen && stage >= 30
        Log("SUCCESS")
        Debug.Notification("Canticle diagnostic: harvest complete")
        Self.Disable()
    ElseIf !exitSeen
        Log("TIMEOUT no exit event; no bark or stage forced")
        Debug.Notification("Canticle diagnostic: no exit event")
    Else
        Log("NO_PROGRESS_AT_CHECK exit received; quest may still have queued work")
        Debug.Notification("Canticle diagnostic: exit OK, no quest progress")
    EndIf
    UnregisterForAnimationEvent(Game.GetPlayer(), ExitEvent)
    diagnosticBusy = False
EndEvent
