Scriptname SNHairWardrobe extends Quest

Actor serana
GlobalVariable style
FormList choices
Armor lastWig
int lastDay = -1
int lastMode = -999
int lastIndex = -1
float retryAt

Event OnInit()
    RegisterForSingleUpdate(5.0)
EndEvent

Event OnUpdate()
    If !serana || !style || !choices
        serana = Game.GetFormFromFile(0x2B74, "Dawnguard.esm") as Actor
        style = Game.GetFormFromFile(0x801, "SNHairWardrobe.esp") as GlobalVariable
        choices = Game.GetFormFromFile(0x802, "SNHairWardrobe.esp") as FormList
    EndIf
    If serana && style && choices && serana.Is3DLoaded() && !serana.IsDead()
        TryChange()
    EndIf
    RegisterForSingleUpdate(6.0)
EndEvent

bool Function Safe(Actor player)
    Return !Utility.IsInMenuMode() && !serana.IsInCombat() && !player.IsInCombat() && !serana.IsInDialogueWithPlayer() && !serana.GetCurrentScene() && !player.GetCurrentScene() && !serana.IsOnMount() && !serana.IsDisabled() && serana.Is3DLoaded()
EndFunction

Function TryChange()
    int mode = style.GetValue() as int
    If mode < -1 || mode > 692
        Return
    EndIf
    bool automatic = mode == -1
    If automatic && !serana.IsPlayerTeammate()
        Return
    EndIf
    float clock = Utility.GetCurrentGameTime()
    int day = (clock - 0.291667) as int
    If lastMode == mode && clock < retryAt
        Return
    EndIf
    Actor player = Game.GetPlayer()
    If !Safe(player)
        Return
    EndIf
    Armor worn = serana.GetEquippedArmorInSlot(31)
    If worn && !choices.HasForm(worn)
        Return
    EndIf
    If mode == lastMode && lastWig == worn && (!automatic || day == lastDay)
        Return
    EndIf
    Armor nextWig
    int index = -1
    If automatic
        float angle = player.GetHeadingAngle(serana)
        If angle > -105.0 && angle < 105.0 && player.HasLOS(serana)
            Return
        EndIf
        If mode == lastMode && day == lastDay && lastWig
            index = lastIndex
            nextWig = lastWig
        Else
            int count = choices.GetSize()
            If count < 2
                Return
            EndIf
            index = Utility.RandomInt(0, count - 1)
            If index == lastIndex
                index = (index + 1) % count
            EndIf
            nextWig = choices.GetAt(index) as Armor
        EndIf
    ElseIf mode > 0
        nextWig = Game.GetFormFromFile(0x900 + mode, "SNHairWardrobe.esp") as Armor
    EndIf
    If mode != 0 && (!nextWig || !choices.HasForm(nextWig))
        Return
    EndIf
    If worn && worn != nextWig
        serana.UnequipItem(worn, false, true)
        serana.RemoveItem(worn, 1, true)
        Utility.Wait(0.35)
    EndIf
    If lastWig && lastWig != nextWig && lastWig != worn && serana.GetItemCount(lastWig) > 0
        serana.RemoveItem(lastWig, 1, true)
    EndIf
    If nextWig && nextWig != worn
        If !Safe(player) || serana.GetEquippedArmorInSlot(31)
            Return
        EndIf
        If serana.GetItemCount(nextWig) == 0
            serana.AddItem(nextWig, 1, true)
        EndIf
        serana.EquipItem(nextWig, false, true)
    EndIf
    lastWig = nextWig
    lastMode = mode
    lastDay = day
    lastIndex = index
    retryAt = clock + 0.01
EndFunction
