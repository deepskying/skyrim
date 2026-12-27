Scriptname BSHairWardrobe extends Quest

Actor frost
GlobalVariable style
FormList choices
Armor original
Armor lastWig
int lastDay = -1
int lastMode = -999
int lastIndex = -1
float retryAt

Event OnInit()
    RegisterForSingleUpdate(5.0)
EndEvent

Event OnUpdate()
    If !frost || !style || !choices || !original
        original = Game.GetFormFromFile(0x904, "BingShuang.esp") as Armor
        frost = Game.GetFormFromFile(0x898, "BingShuang.esp") as Actor
        style = Game.GetFormFromFile(0x801, "BSHairWardrobe.esp") as GlobalVariable
        choices = Game.GetFormFromFile(0x802, "BSHairWardrobe.esp") as FormList
    EndIf
    If original && frost && style && choices && frost.Is3DLoaded() && !frost.IsDead()
        TryChange()
    EndIf
    RegisterForSingleUpdate(6.0)
EndEvent

bool Function Safe(Actor player)
    Return !Utility.IsInMenuMode() && !frost.IsInCombat() && !player.IsInCombat() && !frost.IsInDialogueWithPlayer() && !frost.GetCurrentScene() && !player.GetCurrentScene() && !frost.IsOnMount() && !frost.IsDisabled() && frost.Is3DLoaded()
EndFunction

Function TryChange()
    int mode = style.GetValue() as int
    If mode < -1 || mode > 460
        Return
    EndIf
    bool automatic = mode == -1
    If automatic && !frost.IsPlayerTeammate()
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
    Armor worn = frost.GetEquippedArmorInSlot(31)
    If worn && worn != original && !choices.HasForm(worn)
        Return
    EndIf
    If mode == lastMode && lastWig == worn && (!automatic || day == lastDay)
        Return
    EndIf
    Armor nextWig
    int index = -1
    If automatic
        float angle = player.GetHeadingAngle(frost)
        If angle > -105.0 && angle < 105.0 && player.HasLOS(frost)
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
    ElseIf mode == 0
        nextWig = original
    ElseIf mode > 0
        nextWig = Game.GetFormFromFile(0x900 + mode, "BSHairWardrobe.esp") as Armor
    EndIf
    If mode != 0 && (!nextWig || !choices.HasForm(nextWig))
        Return
    EndIf
    If worn && worn != original && worn != nextWig
        frost.UnequipItem(worn, false, true)
        frost.RemoveItem(worn, 1, true)
        Utility.Wait(0.35)
    EndIf
    If lastWig && lastWig != original && lastWig != nextWig && lastWig != worn && frost.GetItemCount(lastWig) > 0
        frost.RemoveItem(lastWig, 1, true)
    EndIf
    If nextWig && nextWig != worn
        Armor current = frost.GetEquippedArmorInSlot(31)
        If !Safe(player) || (current && current != original && current != nextWig)
            Return
        EndIf
        If frost.GetItemCount(nextWig) == 0
            frost.AddItem(nextWig, 1, true)
        EndIf
        frost.EquipItem(nextWig, false, true)
    EndIf
    lastWig = nextWig
    lastMode = mode
    lastDay = day
    lastIndex = index
    retryAt = clock + 0.01
EndFunction
