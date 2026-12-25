Scriptname WEController extends Quest

FormList Property Markers Auto
FormList Property Bandits Auto
FormList Property Wolves Auto
FormList Property Trolls Auto
FormList Property Beasts Auto
FormList Property Extras Auto
Message Property Menu Auto
Message Property Robbery Auto
Message Property Directions Auto
Message Property Warning Auto
Message Property Help Auto
Faction Property SideA Auto
Faction Property SideB Auto
Spell Property SettingsPower Auto

Actor[] members
Actor[] retired
Float[] retiredAge
Int count = 0
Int eventType = -1
Int split = 0
Float age = 0.0
Float cooldown = 45.0
Float interval = 5.0
Float maintenanceAge = 0.0
Float frequency = 0.5
Bool frequentDefaultApplied = False
Float lastX = 0.0
Float lastY = 0.0
Bool enabled = True
Bool busy = False
Bool speaking = False
Bool resolved = False
ObjectReference anchor
Bool watching = False
Float bearing
Int formation

Event OnInit()
    members = new Actor[20]
    InitRetired()
    frequentDefaultApplied = True
    WEPools.Populate(Extras)
    Game.GetPlayer().AddSpell(SettingsPower, False)
    RegisterForSingleUpdate(interval)
EndEvent

Function Resume()
    ; The player alias repairs a pending timer after loading an existing save.
    ; Never discard members here: their references belong to the saved event.
    InitRetired()
    WEPools.Populate(Extras)
    Game.GetPlayer().AddSpell(SettingsPower, False)
    ; Apply the requested frequent preset once to pre-0.2.1 saves, then
    ; preserve subsequent choices made in the settings menu.
    If !frequentDefaultApplied
        If frequency > 0.0
            cooldown = cooldown * 0.5 / frequency
        EndIf
        frequency = 0.5
        frequentDefaultApplied = True
    EndIf
    If cooldown < 30.0
        cooldown = 30.0
    EndIf
    UnregisterForUpdate()
    RegisterForSingleUpdate(interval)
EndFunction

Function InitRetired()
    ; New arrays are absent in older saves. Never reset existing ownership.
    If retired == None
        retired = new Actor[60]
        retiredAge = new Float[60]
    EndIf
EndFunction

Bool Function Outdoors()
    Actor player = Game.GetPlayer()
    If player.IsDead() || player.IsInCombat() || player.IsFlying()
        Return False
    EndIf
    If player.GetParentCell() == None || player.GetParentCell().IsInterior()
        Return False
    EndIf
    ; Vanilla road markers are available in Tamriel. Other worldspaces are skipped.
    If player.GetWorldSpace() != Game.GetFormFromFile(0x0000003C, "Skyrim.esm") as WorldSpace
        Return False
    EndIf
    Return !Forbidden(player.GetCurrentLocation())
EndFunction

Bool Function Forbidden(Location place)
    While place != None
        If place.HasKeyword(Game.GetFormFromFile(0x00013168, "Skyrim.esm") as Keyword) || place.HasKeyword(Game.GetFormFromFile(0x00013166, "Skyrim.esm") as Keyword) || place.HasKeyword(Game.GetFormFromFile(0x000FC1A3, "Skyrim.esm") as Keyword)
            Return True
        EndIf
        place = place.GetParent()
    EndWhile
    Return False
EndFunction

ObjectReference Function FindAnchor(Bool storyEvent = False)
    Actor player = Game.GetPlayer()
    Int size = Markers.GetSize()
    If size == 0
        Return None
    EndIf
    Int start = Utility.RandomInt(0, size - 1)
    Int n = 0
    While n < size
        ObjectReference point = Markers.GetAt((start + n) % size) as ObjectReference
        If point != None && !point.IsDisabled() && point.GetWorldSpace() == player.GetWorldSpace()
            Float distance = point.GetDistance(player)
            Float heading = player.GetHeadingAngle(point)
            ; Prefer markers along the route, ahead or beside
            ; the player so continuing along the road can reach their dialogue.
            Bool suitable = distance >= 1800.0 && distance <= 4200.0 && Math.Abs(heading) <= 85.0
            If storyEvent
                suitable = distance >= 1500.0 && distance <= 3600.0 && Math.Abs(heading) <= 70.0
            EndIf
            If suitable && Math.Abs(point.GetPositionZ() - player.GetPositionZ()) < 700.0
                If point.GetParentCell() != None && point.GetParentCell().IsAttached() && !Forbidden(point.GetCurrentLocation())
                    ; Leave existing vanilla encounters and residents alone.
                    If Game.FindClosestActorFromRef(point, 500.0) == None
                        Return point
                    EndIf
                EndIf
            EndIf
        EndIf
        n += 1
    EndWhile
    Return None
EndFunction

FormList Function PickPool()
    Int roll = Utility.RandomInt(0, 99)
    Int level = Game.GetPlayer().GetLevel()
    If roll < 30
        Return Bandits
    ElseIf roll < 45
        Return Wolves
    ElseIf roll < 55 && level >= 10
        Return Trolls
    ElseIf roll >= 55 && roll < 65 && level >= 8
        Return Beasts
    ElseIf roll >= 65 && level >= 10 && Extras.GetSize() > 0
        FormList selected = WEPools.Choose(Extras, level)
        If selected != None
            Return selected
        EndIf
    EndIf
    If Utility.RandomInt(0, 1) == 0
        Return Bandits
    EndIf
    Return Wolves
EndFunction

Int Function PartySize(FormList pool)
    If eventType == 5
        Return Utility.RandomInt(4, 8)
    ElseIf eventType == 1
        Return Utility.RandomInt(2, 4)
    ElseIf eventType >= 2
        Return Utility.RandomInt(1, 2)
    EndIf
    Int level = Game.GetPlayer().GetLevel()
    If pool == Bandits || pool == Wolves
        If level >= 20 && Utility.RandomInt(1, 100) <= 12
            Return Utility.RandomInt(5, 7)
        ElseIf level < 8
            Return Utility.RandomInt(2, 3)
        EndIf
        Return Utility.RandomInt(2, 4)
    ElseIf pool == Trolls || pool == Beasts
        If level < 18
            Return 1
        EndIf
    ElseIf level < WEPools.MinimumLevel(pool) + 8
        Return 1
    EndIf
    Return Utility.RandomInt(1, 2)
EndFunction

; Rotate a staggered line, left/right ambush or column along the approach.
Function PositionMember(Actor who, Int slot, Int team)
    Int index = slot
    If team == 1
        index -= split
    EndIf
    Float sign = 1.0
    If index % 2 == 1
        sign = -1.0
    EndIf
    Float lateral = ((index + 1) / 2) * 145.0 * sign
    Float depth = (index % 3) * 80.0
    Float facing = bearing
    If eventType == 5
        depth -= 280.0
        If team == 1
            depth += 560.0
            facing += 180.0
        EndIf
    ElseIf eventType == 4 && team == 1
        depth -= 550.0
    ElseIf eventType == 0
        If formation == 1
            lateral = sign * (180.0 + (index / 2) * 65.0)
            depth = (index / 2) * 150.0 - 210.0
        ElseIf formation == 2
            lateral = sign * 65.0
            depth = (index - 3) * 135.0
        EndIf
    EndIf
    Float sn = Math.Sin(bearing)
    Float cs = Math.Cos(bearing)
    who.MoveTo(anchor, lateral * cs + depth * sn, depth * cs - lateral * sn, 0.0, False)
    If facing >= 360.0
        facing -= 360.0
    EndIf
    who.SetAngle(0.0, 0.0, facing)
EndFunction

Actor Function Spawn(FormList pool, Int slot, Int team, Bool peaceful = False)
    Form base
    If pool == None
        ; LCharHunter for travellers, without a new quest property on old saves.
        base = Game.GetFormFromFile(0x00073FC2, "Skyrim.esm")
    Else
        base = pool.GetAt(Utility.RandomInt(0, pool.GetSize() - 1))
    EndIf
    If pool == Trolls
        Weather current = Weather.GetCurrentWeather()
        If current != None && current.GetClassification() == 3
            base = pool.GetAt(1)
        Else
            base = pool.GetAt(0)
        EndIf
    EndIf
    If base == None
        Return None
    EndIf
    ObjectReference created = anchor.PlaceAtMe(base, 1, True, True)
    Actor who = created as Actor
    If who == None
        If created != None
            created.Delete()
        EndIf
        Return None
    EndIf
    ActorBase actualBase = who.GetActorBase()
    If actualBase == None || actualBase.IsEssential() || actualBase.IsProtected() || actualBase.IsUnique()
        who.Delete()
        Return None
    EndIf
    ; Track ownership before any latent operation, including MoveTo/Enable.
    members[slot] = who
    count = slot + 1
    PositionMember(who, slot, team)
    who.RemoveFromAllFactions()
    who.SetCrimeFaction(None)
    who.SetActorValue("Aggression", 0.0)
    who.IgnoreFriendlyHits(True)
    If team == 0
        who.AddToFaction(SideA)
    Else
        who.AddToFaction(SideB)
    EndIf
    who.SetRestrained(peaceful)
    Return who
EndFunction

; Finish assigning factions before the first actor enters the world.
Function Reveal(Int start)
    While start < count
        members[start].Enable(False)
        start += 1
    EndWhile
EndFunction

; A stray projectile or a modded combat effect can still override faction AI.
; Interrupt only an attack on another member of the same encounter side.
Function GuardAllies()
    Int i = 0
    While i < count
        Actor who = members[i]
        If who != None && who.IsInCombat()
            Actor target = who.GetCombatTarget()
            If target != None && members.Find(target) >= 0
                If (who.IsInFaction(SideA) && target.IsInFaction(SideA)) || (who.IsInFaction(SideB) && target.IsInFaction(SideB))
                    who.StopCombat()
                EndIf
            EndIf
        EndIf
        i += 1
    EndWhile
EndFunction

Function WatchApproach()
    Actor player = Game.GetPlayer()
    If player.IsDead() || player.GetParentCell() == None || player.GetParentCell().IsInterior() || player.GetWorldSpace() != anchor.GetWorldSpace()
        Return
    EndIf
    Int i = 0
    While i < count
        Actor scout = members[i]
        If scout != None && !scout.IsDead() && scout.Is3DLoaded()
            If scout.GetCombatTarget() == player || (scout.GetDistance(player) <= 2100.0 && player.IsDetectedBy(scout) && scout.HasLOS(player))
                AttackPlayer()
                Return
            EndIf
        EndIf
        i += 1
    EndWhile
EndFunction

Function AttackPlayer()
    watching = False
    Int i = 0
    While i < count
        If members[i] != None && !members[i].IsDead()
            members[i].SetRestrained(False)
            members[i].SetActorValue("Aggression", 1.0)
            members[i].StartCombat(Game.GetPlayer())
        EndIf
        i += 1
    EndWhile
    resolved = True
EndFunction

Function StandDown()
    Int i = 0
    While i < count
        If members[i] != None && !members[i].IsDead()
            members[i].SetActorValue("Aggression", 0.0)
            members[i].StopCombatAlarm()
            members[i].SetRestrained(False)
        EndIf
        i += 1
    EndWhile
    resolved = True
EndFunction

Function Begin(Int forcedType = -1)
    If busy || speaking || count > 0 || !Outdoors()
        Return
    EndIf
    busy = True
    Int roll = Utility.RandomInt(0, 99)
    eventType = 0
    If roll >= 70 && roll < 95 && !Game.GetPlayer().IsOnMount()
        eventType = Utility.RandomInt(1, 4)
    ElseIf roll >= 95
        eventType = 5
    EndIf
    If forcedType >= 0 && forcedType <= 5
        eventType = forcedType
    EndIf
    anchor = FindAnchor(eventType >= 1 && eventType <= 4)
    If anchor == None
        cooldown = 10.0
        eventType = -1
        busy = False
        Return
    EndIf
    bearing = anchor.GetAngleZ() + anchor.GetHeadingAngle(Game.GetPlayer())
    If bearing < 0.0
        bearing += 360.0
    ElseIf bearing >= 360.0
        bearing -= 360.0
    EndIf
    formation = Utility.RandomInt(0, 2)
    FormList pool = Bandits
    If eventType == 0
        pool = PickPool()
    ElseIf eventType >= 2 && eventType <= 4
        pool = None
    EndIf
    Int total = PartySize(pool)
    split = total / 2
    Int i = 0
    Bool failed = False
    While i < total && !failed
        Int team = 0
        If eventType == 5 && i >= split
            team = 1
            pool = Wolves
        EndIf
        If Spawn(pool, i, team, eventType >= 1 && eventType <= 4) == None
            failed = True
        EndIf
        i += 1
    EndWhile
    age = 0.0
    resolved = False
    cooldown = Utility.RandomFloat(180.0, 420.0) * frequency
    lastX = Game.GetPlayer().GetPositionX()
    lastY = Game.GetPlayer().GetPositionY()
    watching = False
    If failed
        ; Roll back the entire event; never leave an accidental undersized group.
        Cleanup(True)
        cooldown = 10.0
        busy = False
        Return
    EndIf
    Reveal(0)
    If eventType == 0
        watching = True
        WatchApproach()
    ElseIf eventType == 5
        i = 0
        While i < count
            If i < split
                members[i].StartCombat(members[split])
            Else
                members[i].StartCombat(members[0])
            EndIf
            i += 1
        EndWhile
        resolved = True
    Else
        Debug.Notification("路边有人正在向你招呼。")
    EndIf
    busy = False
EndFunction

Function Story()
    Actor player = Game.GetPlayer()
    If speaking || busy || resolved || count == 0 || player.IsDead() || player.IsInCombat() || player.IsOnMount() || player.GetParentCell() == None || player.GetParentCell().IsInterior() || player.GetWorldSpace() != anchor.GetWorldSpace()
        Return
    EndIf
    Actor leader = members[0]
    If leader == None || leader.IsDead()
        StandDown()
        Return
    EndIf
    If leader.GetDistance(player) > 650.0 || !leader.HasLOS(player)
        Return
    EndIf
    speaking = True
    Int answer = -1
    If eventType == 1
        Int toll = player.GetLevel() * 15 + 50
        answer = Robbery.Show(toll)
        If answer == 0
            Form gold = Game.GetFormFromFile(0x0000000F, "Skyrim.esm")
            If player.GetItemCount(gold) >= toll
                player.RemoveItem(gold, toll, True)
                StandDown()
            Else
                Debug.MessageBox("强盗头目：钱不够？那就把装备留下！")
                AttackPlayer()
            EndIf
        ElseIf answer == 1 && player.GetActorValue("Speechcraft") >= Utility.RandomInt(25, 80)
            Debug.MessageBox("强盗头目：算你走运。弟兄们，让他过去。")
            StandDown()
        Else
            AttackPlayer()
        EndIf
    ElseIf eventType == 2
        answer = Directions.Show()
        If answer == 0 && Utility.RandomInt(0, 99) < 35
            Debug.MessageBox("问路人：谢谢你停下来。现在，交出你的钱！")
            AttackPlayer()
        Else
            StandDown()
        EndIf
    ElseIf eventType == 3
        answer = Warning.Show()
        ; Warning party leaves peacefully. Heeding the warning grants a longer break.
        If answer == 0
            cooldown += 120.0
        EndIf
        StandDown()
    ElseIf eventType == 4
        answer = Help.Show()
        If answer == 0
            Debug.MessageBox("领路人：谢谢！附近有强盗，我们一起守住这里！")
            split = count
            Int limit = split + Utility.RandomInt(2, 4)
            If limit > members.Length
                limit = members.Length
            EndIf
            While count < limit
                If Spawn(Bandits, count, 1) == None
                    limit = count
                EndIf
            EndWhile
            If count == split
                Debug.Notification("追兵似乎已经放弃了。")
                StandDown()
            Else
                Reveal(split)
                Int i = 0
                While i < count
                    If !members[i].IsDead()
                        members[i].SetRestrained(False)
                        If i < split
                            members[i].StartCombat(members[split])
                        Else
                            members[i].StartCombat(player)
                        EndIf
                    EndIf
                    i += 1
                EndWhile
                resolved = True
            EndIf
        Else
            StandDown()
        EndIf
    EndIf
    speaking = False
EndFunction

Function Cleanup(Bool rollback = False)
    If speaking
        Return
    EndIf
    Actor player = Game.GetPlayer()
    Int i = 0
    If !rollback
        While i < count
            Actor who = members[i]
            If who != None && who.GetWorldSpace() == player.GetWorldSpace() && !player.GetParentCell().IsInterior()
                If who.GetDistance(player) < 7000.0
                    Return
                EndIf
                If who.IsInCombat() && who.GetDistance(player) < 12000.0
                    Return
                EndIf
            EndIf
            i += 1
        EndWhile
        If age < 300.0
            Return
        EndIf
    EndIf
    i = 0
    While i < count
        Actor owned = members[i]
        If owned != None
            owned.SetRestrained(False)
            owned.StopCombatAlarm()
            owned.Disable(False)
            owned.Delete()
            members[i] = None
        EndIf
        i += 1
    EndWhile
    count = 0
    anchor = None
    eventType = -1
EndFunction

Function RetireEvent()
    ; Release the active slot without deleting loot or abandoning references.
    ; A nearby living participant or an ongoing fight still blocks new events.
    If count == 0 || speaking || busy
        Return
    EndIf
    Actor player = Game.GetPlayer()
    Bool sameWorld = player.GetParentCell() != None && !player.GetParentCell().IsInterior()
    Int i = 0
    While i < count
        Actor who = members[i]
        If who != None && !who.IsDead()
            If age < 60.0
                Return
            EndIf
            If sameWorld && who.GetWorldSpace() == player.GetWorldSpace()
                Float distance = who.GetDistance(player)
                If distance < 4500.0 || (who.IsInCombat() && distance < 12000.0)
                    Return
                EndIf
            EndIf
        EndIf
        i += 1
    EndWhile
    Int free = 0
    i = 0
    While i < retired.Length
        If retired[i] == None
            free += 1
        EndIf
        i += 1
    EndWhile
    ; Bounded backlog: keep managing this event if all slots are occupied.
    If free < count
        Return
    EndIf
    Int slot = 0
    i = 0
    While i < count
        If members[i] != None
            While retired[slot] != None
                slot += 1
            EndWhile
            If !resolved && !watching
                members[i].SetRestrained(False)
            EndIf
            retired[slot] = members[i]
            retiredAge[slot] = age
            members[i] = None
        EndIf
        i += 1
    EndWhile
    count = 0
    anchor = None
    eventType = -1
EndFunction

Function CleanupRetired(Float elapsed)
    ; Each archived actor retains the original five-minute minimum lifetime
    ; and distance protections. Only references created by this quest enter here.
    Actor player = Game.GetPlayer()
    Bool exterior = player.GetParentCell() != None && !player.GetParentCell().IsInterior()
    Int i = 0
    While i < retired.Length
        Actor who = retired[i]
        If who != None
            retiredAge[i] = retiredAge[i] + elapsed
            Bool safe = retiredAge[i] >= 300.0
            If exterior && who.GetWorldSpace() == player.GetWorldSpace()
                Float distance = who.GetDistance(player)
                If distance < 7000.0 || (who.IsInCombat() && distance < 12000.0)
                    safe = False
                EndIf
            EndIf
            If safe
                who.SetRestrained(False)
                who.StopCombatAlarm()
                who.Disable(False)
                who.Delete()
                retired[i] = None
                retiredAge[i] = 0.0
            EndIf
        EndIf
        i += 1
    EndWhile
EndFunction

Event OnUpdate()
    If !Utility.IsInMenuMode() && !busy && !speaking
        maintenanceAge += interval
        If maintenanceAge >= 5.0
            busy = True
            CleanupRetired(maintenanceAge)
            maintenanceAge = 0.0
            busy = False
        EndIf
        If enabled && cooldown > 0.0
            cooldown -= interval
        EndIf
        If count > 0
            age += interval
            busy = True
            GuardAllies()
            busy = False
            If watching
                busy = True
                WatchApproach()
                busy = False
            ElseIf !resolved
                If members[0] != None && members[0].IsInCombat()
                    If members[0].GetCombatTarget() == Game.GetPlayer()
                        AttackPlayer()
                    Else
                        StandDown()
                    EndIf
                Else
                    Story()
                EndIf
            EndIf
            If maintenanceAge == 0.0
                busy = True
                Cleanup()
                busy = False
                RetireEvent()
            EndIf
        ElseIf enabled
            Float dx = Game.GetPlayer().GetPositionX() - lastX
            Float dy = Game.GetPlayer().GetPositionY() - lastY
            If cooldown <= 0.0 && dx * dx + dy * dy >= 1500000.0
                Begin()
            EndIf
        EndIf
    EndIf
    ; Check detection quickly for mounted players, keep housekeeping at 5s.
    interval = 5.0
    If count > 0 && !resolved
        interval = 1.0
    EndIf
    RegisterForSingleUpdate(interval)
EndEvent

Function Settings()
    If speaking || busy
        Return
    EndIf
    speaking = True
    Int result = Menu.Show()
    If result == 0
        enabled = !enabled
        If enabled
            Debug.MessageBox("已开启野外遭遇。")
        Else
            Debug.MessageBox("已暂停新事件，已有事件会继续正常清理。")
        EndIf
    ElseIf result == 1
        frequency = 0.5
    ElseIf result == 2
        frequency = 1.0
    ElseIf result == 3
        frequency = 2.0
    EndIf
    speaking = False
    If result == 4 || result == 5
        If count > 0
            Debug.MessageBox("当前仍有一场遭遇。结束战斗或远离成员后再试；待清理列表满时还需等待旧成员清理。")
        ElseIf !Outdoors()
            Debug.MessageBox("请在泰姆瑞尔野外、非战斗状态下测试。")
        Else
            If result == 5
                Begin(0)
            Else
                Begin()
            EndIf
            If count == 0
                Debug.MessageBox("未能生成遭遇。请沿野外道路前进或调整朝向后再试。")
            Else
                Debug.MessageBox("测试事件已生成，共 " + count + " 名成员。距离约 " + anchor.GetDistance(Game.GetPlayer()) + " 游戏单位。剧情事件位于前方或侧面。")
            EndIf
        EndIf
    EndIf
EndFunction
