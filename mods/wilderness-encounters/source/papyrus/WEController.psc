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

; 1.0 fields are initialized lazily for existing quest instances.
Bool[] disabledGroups
Int[] recent
Int cursor = 0
Int[] plan
Int mode = 0
Int phase = 0
Int waves = 0
Float nextWave = 0.0
Float nextWalk = 0.0
Bool warned = False
Bool escortDone = False
Int bounty = 0
Int grudges = 0
Float contractDay = 0.0
Float revengeDay = 0.0
Float curseDay = 0.0
Float merchantDay = 0.0
Bool revengeFinal = False
Bool curseFinal = False
Bool discount = False
Float fatigue = 0.0
ObjectReference prop
ObjectReference route
ObjectReference[] oldProps

Bool terrain
Bool engaged
Bool moraleChecked
Float trailX
Float trailY
Float travelX
Float travelY
Float[] usedX
Float[] usedY
Float lastSight
Float nextSearch
ObjectReference searchPoint

; Snapshot per encounter. Persistent history is updated only after a real fight.
Bool adaptive = True
Bool elites = True
Int tier = 1
Int allies = 0
Float history = 0.0
Float fightStart
Float startHP
Float lowHP
Bool measuring
Actor champion
Int affix
Int testAffix
Float nextProc
Float bonus
Bool triggered
Bool paid
Bool trialScene
Bool spawningFragment

Event OnInit()
    members = new Actor[20]
    InitRetired()
    InitJourney()
    frequentDefaultApplied = True
    WEPools.Populate(Extras)
    Game.GetPlayer().AddSpell(SettingsPower, False)
    RegisterForSingleUpdate(interval)
EndEvent

Function Resume()
    ; The player alias repairs a pending timer after loading an existing save.
    ; Never discard members here: their references belong to the saved event.
    InitRetired()
    InitJourney()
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
            If travelX != 0.0 || travelY != 0.0
                Float dot = (point.GetPositionX() - player.GetPositionX()) * travelX + (point.GetPositionY() - player.GetPositionY()) * travelY
                If distance > 0.0
                    heading = Math.Acos(dot / distance)
                EndIf
            EndIf
            ; Prefer markers along the route, ahead or beside
            ; the player so continuing along the road can reach their dialogue.
            Bool suitable = distance >= 1800.0 && distance <= 4200.0 && Math.Abs(heading) <= 85.0
            If eventType == 9
                suitable = distance >= 1600.0 && distance <= 3300.0 && Math.Abs(heading) >= 110.0
            ElseIf storyEvent
                suitable = distance >= 1500.0 && distance <= 3600.0 && Math.Abs(heading) <= 70.0
            EndIf
            If suitable && Math.Abs(point.GetPositionZ() - player.GetPositionZ()) < 700.0
                If point.GetParentCell() != None && point.GetParentCell().IsAttached() && !Forbidden(point.GetCurrentLocation())
                    ; Leave existing vanilla encounters and residents alone.
                    If Game.FindClosestActorFromRef(point, 500.0) == None
                        If !terrain
                            Return point
                        EndIf
                        Float[] ground = WESense.Ground(point, 0.0, 0.0, IsAmbush())
                        If ground && ground.Length == 3
                            Return point
                        EndIf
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
    If adaptive && (pool == Bandits || pool == Wolves)
        If tier == 0
            Return 2
        ElseIf tier >= 3 && level >= 12
            Return Utility.RandomInt(3, 3 + tier)
        EndIf
    EndIf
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
Bool Function PositionMember(Actor who, Int slot, Int team)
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
    If eventType == 5 || (eventType >= 6 && mode == 2)
        depth -= 280.0
        If team == 1
            depth += 560.0
            facing += 180.0
        EndIf
    ElseIf eventType >= 6 && slot >= split
        If eventType == 6
            lateral = sign * 520.0
        ElseIf eventType == 7 || eventType == 34
            depth -= 850.0
        Else
            depth -= 440.0
            lateral += sign * 130.0
        EndIf
    ElseIf eventType == 4 && team == 1
        depth -= 550.0
    ElseIf eventType == 0 || (eventType >= 6 && mode == 1)
        If formation == 1
            lateral = sign * (180.0 + (index / 2) * 65.0)
            depth = (index / 2) * 150.0 - 210.0
        ElseIf formation == 2
            lateral = sign * 65.0
            depth = (index - 3) * 135.0
        EndIf
    EndIf
    If IsAmbush() && Ranged(who)
        depth -= 220.0
    EndIf
    Float sn = Math.Sin(bearing)
    Float cs = Math.Cos(bearing)
    Float dx = lateral * cs + depth * sn
    Float dy = depth * cs - lateral * sn
    Float dz = 0.0
    Bool fragment = spawningFragment && champion && champion.IsDead()
    If fragment
        dx = champion.GetPositionX() - anchor.GetPositionX() + sign * 120.0
        dy = champion.GetPositionY() - anchor.GetPositionY()
        dz = champion.GetPositionZ() - anchor.GetPositionZ()
    EndIf
    If terrain
        Bool placed = False
        Int retry = 0
        While retry < 3 && !placed
            Float[] point
            If fragment
                point = WESense.Ground(champion, sign * (120.0 + retry * 60.0), 0.0, False, True)
                If point && point.Length == 3
                    point[0] = point[0] + champion.GetPositionX() - anchor.GetPositionX()
                    point[1] = point[1] + champion.GetPositionY() - anchor.GetPositionY()
                    point[2] = point[2] + champion.GetPositionZ() - anchor.GetPositionZ()
                EndIf
            Else
                point = WESense.Ground(anchor, dx, dy, IsAmbush() && !engaged, engaged)
            EndIf
            If point && point.Length == 3 && Separated(point[0], point[1], slot)
                dx = point[0]
                dy = point[1]
                dz = point[2]
                placed = True
            Else
                dx = dx * 0.65 + sign * 95.0 * cs
                dy = dy * 0.65 - sign * 95.0 * sn
            EndIf
            retry += 1
        EndWhile
        If !placed
            Return False
        EndIf
    EndIf
    usedX[slot] = dx
    usedY[slot] = dy
    who.MoveTo(anchor, dx, dy, dz, False)
    If facing >= 360.0
        facing -= 360.0
    EndIf
    who.SetAngle(0.0, 0.0, facing)
    Return True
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
    Return MakeMember(base, slot, team, peaceful)
EndFunction

Actor Function MakeMember(Form base, Int slot, Int team, Bool peaceful)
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
    If !PositionMember(who, slot, team)
        who.Delete()
        members[slot] = None
        count = slot
        Return None
    EndIf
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
            If target && (target == Game.GetPlayer() || target.IsPlayerTeammate()) && FriendlyEscort(i)
                who.StopCombat()
            ElseIf target != None && members.Find(target) >= 0
                If (who.IsInFaction(SideA) && target.IsInFaction(SideA)) || (who.IsInFaction(SideB) && target.IsInFaction(SideB))
                    who.StopCombat()
                EndIf
            EndIf
        EndIf
        i += 1
    EndWhile
EndFunction

Function WatchApproach(Float limit = 2100.0)
    Actor player = Game.GetPlayer()
    If player.IsDead() || player.GetParentCell() == None || player.GetParentCell().IsInterior() || player.GetWorldSpace() != anchor.GetWorldSpace()
        Return
    EndIf
    Int i = 0
    While i < count
        Actor scout = members[i]
        If scout != None && !scout.IsDead() && scout.Is3DLoaded()
            If scout.GetCombatTarget() == player || (scout.GetDistance(player) <= limit && player.IsDetectedBy(scout) && scout.HasLOS(player))
                AttackPlayer()
                Return
            EndIf
        EndIf
        i += 1
    EndWhile
EndFunction

Function AttackPlayer()
    watching = False
    engaged = True
    lastSight = age
    StartChallenge()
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
    engaged = False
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
    eventType = forcedType
    If forcedType == -1
        eventType = PickScene()
    EndIf
    If eventType < 0 || eventType > 64
        cooldown = 20.0
        busy = False
        Return
    EndIf
    Bool dialogue = eventType >= 1 && eventType <= 4
    If eventType >= 6
        plan = WEBook.Plan(eventType)
        dialogue = plan[0] == 4 || plan[0] == 5 || plan[0] == 7
    EndIf
    anchor = FindAnchor(dialogue)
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
    trialScene = testAffix > 0
    RateParty()
    engaged = False
    moraleChecked = False
    lastSight = 0.0
    nextSearch = 0.0
    formation = Utility.RandomInt(0, 2)
    Int i = 0
    Bool failed = False
    If eventType >= 6
        failed = !StageScene()
    Else
        FormList pool = Bandits
        If eventType == 0
            If trialScene
                pool = Bandits
            Else
                pool = PickPool()
            EndIf
        ElseIf eventType >= 2 && eventType <= 4
            pool = None
        EndIf
        Int total = PartySize(pool)
        split = total / 2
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
    EndIf
    age = 0.0
    resolved = False
    cooldown = Utility.RandomFloat(180.0, 420.0) * frequency
    lastX = Game.GetPlayer().GetPositionX()
    lastY = Game.GetPlayer().GetPositionY()
    watching = False
    If failed || !Outdoors() || playerTooFar()
        ; Roll back the entire event; never leave an accidental undersized group.
        Cleanup(True)
        cooldown = 10.0
        busy = False
        Return
    EndIf
    Reveal(0)
    RememberScene()
    If eventType >= 6
        LaunchScene()
    ElseIf eventType == 0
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
        If prop && player.GetParentCell() && !player.GetParentCell().IsInterior() && prop.GetWorldSpace() == player.GetWorldSpace() && prop.GetDistance(player) < 7000.0
            Return
        EndIf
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
    If !rollback
        LeaveScene()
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
    ClearProp(prop)
    prop = None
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
    ; Empty intervals between waves and corpse-only ambushes still own the site.
    If eventType >= 6 && phase != 3 && (waves > 0 || mode == 6)
        If sameWorld && player.GetWorldSpace() == anchor.GetWorldSpace() && player.GetDistance(anchor) < 4500.0 && age < 300.0
            Return
        EndIf
    EndIf
    Int i = 0
    While i < count
        Actor who = members[i]
        If who != None && !who.IsDead()
            If age < 60.0
                Return
            EndIf
            If sameWorld && !who.IsDisabled() && who.GetWorldSpace() == player.GetWorldSpace()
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
    LeaveScene()
    Int slot = 0
    i = 0
    While i < count
        If members[i] != None
            While retired[slot] != None
                slot += 1
            EndWhile
            If (!resolved && !watching) || eventType == 42
                members[i].SetRestrained(False)
            EndIf
            If prop
                oldProps[slot] = prop
                prop = None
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
            If safe && oldProps[i] && exterior && oldProps[i].GetWorldSpace() == player.GetWorldSpace() && oldProps[i].GetDistance(player) < 7000.0
                safe = False
            EndIf
            If safe
                ClearProp(oldProps[i])
                oldProps[i] = None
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
        If Game.GetPlayer().IsInCombat()
            fatigue = 180.0
        ElseIf fatigue > 0.0
            fatigue -= interval
        EndIf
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
            If measuring
                ChallengeTick()
            EndIf
            GuardAllies()
            If engaged && maintenanceAge == 0.0
                BattleAI()
            EndIf
            busy = False
            If eventType >= 6
                busy = True
                SceneTick()
                busy = False
            ElseIf watching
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
            TrackMovement()
            Float dx = Game.GetPlayer().GetPositionX() - lastX
            Float dy = Game.GetPlayer().GetPositionY() - lastY
            If cooldown <= 0.0 && dx * dx + dy * dy >= 1500000.0
                Begin()
            EndIf
        EndIf
    EndIf
    ; Check detection quickly for mounted players, keep housekeeping at 5s.
    interval = 5.0
    If count > 0 && (!resolved || measuring)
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
    If result == 7
        DifficultyMenu()
    ElseIf result == 6
        Categories()
    ElseIf result == 0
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

Form Function Vanilla(Int id)
    Return Game.GetFormFromFile(id, "Skyrim.esm")
EndFunction

Function InitJourney()
    If disabledGroups == None
        disabledGroups = new Bool[12]
        recent = new Int[5]
        Int i = 0
        While i < recent.Length
            recent[i] = -1
            i += 1
        EndWhile
        oldProps = new ObjectReference[60]
    EndIf
    terrain = SKSE.GetPluginVersion("WildernessSense") >= 0
    If terrain
        If affix == 3 && champion && !champion.IsDead()
            WESense.Track(champion)
        Else
            WESense.Track(None)
        EndIf
    EndIf
    trailX = Game.GetPlayer().GetPositionX()
    trailY = Game.GetPlayer().GetPositionY()
    travelX = 0.0
    travelY = 0.0
    If usedX == None
        usedX = new Float[20]
        usedY = new Float[20]
    EndIf
    RegisterForModEvent("WEJourneyWalk", "WalkRoute")
EndFunction

; Synchronous PathToReference must never block the quest's maintenance timer.
Event WalkRoute(String key, String destination, Float speed, Form sender)
    Actor walker = sender as Actor
    If walker && members.Find(walker) >= 0 && !walker.IsDead()
        ObjectReference goal = route
        If destination == "center"
            goal = anchor
        ElseIf destination == "search"
            goal = searchPoint
        ElseIf destination == "player"
            goal = Game.GetPlayer()
        EndIf
        If goal && walker.GetWorldSpace() == goal.GetWorldSpace()
            walker.PathToReference(goal, speed)
            If destination == "patrol" && members.Find(walker) >= 0 && route == goal && !walker.IsInCombat() && !walker.IsDead() && anchor
                walker.PathToReference(anchor, speed)
            EndIf
        EndIf
    EndIf
EndEvent

Function March(Int first, Int last, Float speed = 0.5)
    If route == None
        route = anchor.PlaceAtMe(Vanilla(0x3B), 1, True)
        If route
            Float dx = -950.0 * Math.Sin(bearing)
            Float dy = -950.0 * Math.Cos(bearing)
            If terrain
                Float[] point = WESense.Ground(anchor, dx, dy, False)
                If !point || point.Length != 3
                    ClearProp(route)
                    route = None
                    Return
                EndIf
                route.MoveTo(anchor, point[0], point[1], point[2])
            Else
                route.MoveTo(anchor, dx, dy)
            EndIf
        EndIf
    EndIf
    While first < last
        If eventType == 25 || eventType == 30 || eventType == 35 || eventType == 36
            members[first].SendModEvent("WEJourneyWalk", "patrol", speed)
        Else
            members[first].SendModEvent("WEJourneyWalk", "route", speed)
        EndIf
        first += 1
    EndWhile
EndFunction

Int Function PickScene()
    Actor player = Game.GetPlayer()
    Location place = player.GetCurrentLocation()
    While place && !place.HasKeyword(Vanilla(0x16771) as Keyword)
        place = place.GetParent()
    EndWhile
    Int hold = 0
    If place
        hold = place.GetFormID()
    EndIf
    Int region = 0
    Int crime = 0
    If hold == 0x16772
        region = 1
        crime = 0x267EA
    ElseIf hold == 0x1676C
        region = 2
        crime = 0x2816B
    ElseIf hold == 0x1676F
        region = 2
        crime = 0x28170
    ElseIf hold == 0x1676B
        region = 3
        crime = 0x2816F
    ElseIf hold == 0x1676D
        region = 3
        crime = 0x2816E
    ElseIf hold == 0x16769
        crime = 0x2816C
    ElseIf hold == 0x1676A
        crime = 0x267E3
    ElseIf hold == 0x1676E
        crime = 0x2816D
    ElseIf hold == 0x16770
        crime = 0x29DB0
    EndIf
    bounty = 0
    If crime > 0
        bounty = (Vanilla(crime) as Faction).GetCrimeGold()
    EndIf
    Float now = Utility.GetCurrentGameTime()
    Float hour = (now - Math.Floor(now)) * 24.0
    Weather sky = Weather.GetCurrentWeather()
    Bool[] ok = new Bool[15]
    ok[1] = bounty > 0
    ok[2] = grudges >= 2
    ok[3] = hour >= 20.0 || hour < 5.0
    ok[4] = player.HasKeyword(Vanilla(0xA82BB) as Keyword) || player.IsInFaction(Vanilla(0x27242) as Faction)
    ok[5] = contractDay > 0 && now >= contractDay
    ok[6] = hold == 0x16769
    ok[7] = region == 1 || region == 3
    ok[8] = hour >= 23.0 || hour < 2.0
    If sky
        ok[9] = WEBook.IsSnow(sky.GetFormID())
        ok[10] = WEBook.IsStorm(sky.GetFormID())
        ok[11] = WEBook.IsFog(sky.GetFormID())
    EndIf
    ok[12] = revengeDay > 0 && now >= revengeDay
    ok[13] = merchantDay > 0 && now >= merchantDay
    ok[14] = curseDay > 0 && now >= curseDay
    Return WEBook.Choose(player.GetLevel(), player.IsOnMount(), ok, disabledGroups, recent, region)
EndFunction

Function RememberScene()
    recent[cursor] = eventType
    cursor = (cursor + 1) % 5
EndFunction

Bool Function AddCast(Int templateID, Int team, Bool waitHere)
    If count >= members.Length
        Return False
    EndIf
    Form template
    ; Rotate in an eligible optional species for the territorial fight or boss.
    If count == 0 && (eventType == 22 || eventType == 54) && Extras.GetSize() > 0 && Utility.RandomInt(0, 1) == 1
        FormList species = WEPools.Choose(Extras, Game.GetPlayer().GetLevel())
        If species
            Return Spawn(species, count, team, waitHere) != None
        EndIf
    EndIf
    If eventType == 49
        FormList goblins = Game.GetFormFromFile(0x903, "WildernessEncounters.esp") as FormList
        If goblins && goblins.GetSize() > 0 && Game.GetPlayer().GetLevel() >= WEPools.MinimumLevel(goblins)
            Return Spawn(goblins, count, team, waitHere) != None
        EndIf
    EndIf
    If templateID < 0
        template = Game.GetFormFromFile(0 - templateID, "Dawnguard.esm")
    Else
        template = Vanilla(templateID)
    EndIf
    Return template != None && MakeMember(template, count, team, waitHere) != None
EndFunction

Bool Function StageScene()
    mode = plan[0]
    split = plan[1]
    waves = plan[3]
    phase = 0
    nextWave = 0
    nextWalk = 0
    warned = False
    escortDone = False
    Int n = split
    Bool hold = mode == 4 || mode == 5 || mode == 7
    If mode == 2
        n += plan[2]
    EndIf
    Int i = 0
    While i < n
        If i < split
            If !AddCast(plan[4+i], 0, hold || eventType == 42)
                Return False
            EndIf
        ElseIf !AddCast(plan[10+i-split], 1, False)
            Return False
        EndIf
        i += 1
    EndWhile
    If eventType == 11 && bounty >= 500
        If !AddCast(plan[4], 0, False)
            Return False
        EndIf
    EndIf
    If adaptive && tier == 0 && waves > 1 && mode == 8
        waves -= 1
    ElseIf adaptive && tier == 4 && mode == 8 && waves < 4
        waves += 1
    EndIf
    If adaptive && (mode == 8 || eventType == 6 || eventType == 10) && tier >= 3 && fatigue <= 0
        If !AddCast(plan[4], 0, False)
            Return False
        EndIf
    EndIf
    If eventType == 46 || eventType == 50
        prop = anchor.PlaceAtMe(Vanilla(0xF8478), 1, True, True)
        If !prop
            Return False
        EndIf
        prop.AddItem(Vanilla(15), Utility.RandomInt(50, 145), True)
        prop.AddItem(Vanilla(0x3EADE), 2, True)
    ElseIf eventType == 58
        prop = anchor.PlaceAtMe(Vanilla(0x2362E), 1, True, True)
    ElseIf eventType == 48
        prop = anchor.PlaceAtMe(Vanilla(0x10B165), 1, True, True)
    EndIf
    If prop
        If terrain
            Float[] floorSpot = WESense.Ground(anchor, 190.0, 0.0, False)
            If !floorSpot || floorSpot.Length != 3
                Return False
            EndIf
            prop.MoveTo(anchor, floorSpot[0], floorSpot[1], floorSpot[2])
        Else
            prop.MoveTo(anchor, 190.0, 0.0)
        EndIf
        prop.Enable(False)
    EndIf
    Return True
EndFunction

Function Cue(Int id)
    Sound clip = Vanilla(id) as Sound
    If clip
        clip.Play(anchor)
    EndIf
EndFunction

Function LaunchScene()
    Actor lead = members[0]
    If eventType == 8
        lead.DamageActorValue("Health", lead.GetActorValue("Health") * 0.3)
    ElseIf eventType == 9
        Int chaser = 0
        While chaser < count
            members[chaser].SendModEvent("WEJourneyWalk", "player", 1.0)
            chaser += 1
        EndWhile
    ElseIf eventType == 17
        ; Both patrols converge on the road before hostilities.
        Int soldier = 0
        While soldier < count
            members[soldier].SendModEvent("WEJourneyWalk", "center", 0.6)
            soldier += 1
        EndWhile
    ElseIf mode == 2
        Cue(0x10C43F)
        Int i = 0
        While i < count
            If i >= split
                members[i].StartCombat(members[0])
            ElseIf eventType != 42 && eventType != 23 && !(eventType == 18 && i == 2)
                members[i].StartCombat(members[split])
            EndIf
            i += 1
        EndWhile
        phase = 1
    ElseIf eventType == 24
        members[1].SetScale(0.48)
    ElseIf eventType == 25 || eventType == 30 || eventType == 35 || eventType == 36
        Int walker = 0
        While walker < count
            members[walker].SetRestrained(False)
            walker += 1
        EndWhile
        March(0, count)
    ElseIf eventType == 26
        members[1].KillSilent()
    ElseIf eventType == 28 || eventType == 37 || eventType == 43
        lead.DamageActorValue("Health", lead.GetActorValue("Health") * 0.55)
        If eventType == 28
            lead.ModActorValue("AttackDamageMult", 0.4)
        EndIf
    ElseIf eventType == 29 || eventType == 34
        lead.SetGhost(True)
        lead.SetAlpha(0.36)
    ElseIf eventType == 13
        lead.StartSneaking()
    ElseIf eventType == 33
        (Game.GetFormFromFile(0xA60, "WildernessEncounters.esp") as Sound).Play(anchor)
    ElseIf eventType == 47 || eventType == 46 || eventType == 50
        If eventType == 47
            lead.AddItem(Vanilla(0xF33D1), 1, True)
        EndIf
        lead.KillSilent()
    ElseIf eventType == 49 || eventType == 53
        lead.AddItem(Vanilla(15), Utility.RandomInt(200, 400), True)
        If eventType == 49
            March(0, 1, 1.0)
        EndIf
    ElseIf eventType == 54
        lead.SetScale(1.22)
        lead.ModActorValue("HealRate", 3.0)
        lead.AddItem(Vanilla(0x63B47), 1, True)
    ElseIf eventType == 58 || eventType == 32
        Cue(0x4E793)
    EndIf
    If eventType == 62 && revengeFinal
        lead.ModActorValue("Health", 120.0)
        lead.AddItem(Vanilla(0x63B42), 1, True)
    ElseIf eventType == 64 && curseFinal
        AddCast(0xE104F, 0, False)
        Reveal(split)
    EndIf
EndFunction

Function ClearProp(ObjectReference item)
    If item
        item.Disable(False)
        item.Delete()
    EndIf
EndFunction

Function FinishScene()
    phase = 3
    waves = 0
    resolved = True
    If eventType == 58
        ClearProp(prop)
        prop = None
    EndIf
EndFunction

Bool Function Trade(Int costID, Int amount, Int rewardID, Int quantity)
    Actor player = Game.GetPlayer()
    Form cost = Vanilla(costID)
    If player.GetItemCount(cost) < amount
        Debug.Notification("你没有足够的物品完成交换。")
        Return False
    EndIf
    player.RemoveItem(cost, amount, True)
    player.AddItem(Vanilla(rewardID), quantity)
    Return True
EndFunction

Function TalkScene()
    Message prompt = Game.GetFormFromFile(0xA00 + eventType, "WildernessEncounters.esp") as Message
    If !prompt
        StandDown()
        FinishScene()
        Return
    EndIf
    speaking = True
    Int choice = prompt.Show()
    speaking = False
    StandDown()
    If choice != 0
        FinishScene()
        Return
    EndIf
    Actor player = Game.GetPlayer()
    If eventType == 8 || mode == 7
        AttackPlayer()
        phase = 1
        nextWave = age + 2.0
        resolved = False
        Return
    ElseIf mode == 5 || eventType == 38
        phase = 2
        resolved = False
        nextWave = age + 3.0
        If eventType == 45
            March(0, split, 1.0)
        EndIf
        Return
    ElseIf eventType == 35 || eventType == 63
        Int price = 40
        If eventType == 63 || discount
            price = 20
        EndIf
        If eventType == 63
            merchantDay = 0
            discount = True
            player.AddItem(Vanilla(0x63B44))
        EndIf
        Trade(15, price, 0x3EADD, 2)
    ElseIf eventType == 36
        Trade(15, 80, 0x63B45, 1)
    ElseIf eventType == 37
        If Trade(0x3EADD, 1, 0x63B45, 1)
            members[0].RestoreActorValue("Health", 500.0)
        EndIf
    ElseIf eventType == 39
        If curseDay > 0
            Debug.MessageBox("诗人：有人说，那些没被打断的咒语，会在第二天长出白骨。")
        ElseIf grudges > 0
            Debug.MessageBox("诗人：酒馆里有人在打听你的相貌。那些被你打散的强盗还没死心。")
        Else
            Debug.MessageBox("诗人：午夜前后别追着狼嚎走。叫声只有一个方向，狼可不止一群。")
        EndIf
    ElseIf eventType == 40
        Trade(0x63B45, 1, 15, 160)
    ElseIf eventType == 48
        If player.GetItemCount(Vanilla(0x63B45)) > 0
            player.RemoveItem(Vanilla(0x63B45), 1, True)
            String stat = "Health"
            Int roll = Utility.RandomInt(0, 2)
            If roll == 1
                stat = "Stamina"
            ElseIf roll == 2
                stat = "Magicka"
            EndIf
            player.RestoreActorValue(stat, 300.0)
            cooldown += 180.0
            Debug.Notification("祭坛恢复了你的力量，旅途将暂时平静。")
        Else
            Debug.Notification("你没有石榴石。")
        EndIf
    EndIf
    FinishScene()
EndFunction

Int Function Living(Int first, Int last)
    Int total = 0
    While first < last
        If members[first] && !members[first].IsDead()
            total += 1
        EndIf
        first += 1
    EndWhile
    Return total
EndFunction

Function Reinforce()
    Int start = count
    Int team = 0
    If mode == 5 || mode == 6
        team = 1
    EndIf
    Int i = 0
    While i < plan[2]
        If !AddCast(plan[10+i], team, False)
            waves = 0
            i = plan[2]
        Else
            i += 1
        EndIf
    EndWhile
    Reveal(start)
    i = start
    While i < count
        members[i].SetActorValue("Aggression", 1.0)
        members[i].StartCombat(Game.GetPlayer())
        i += 1
    EndWhile
    If mode == 5 && count > start && eventType != 45
        i = 0
        While i < split
            If !members[i].IsDead()
                members[i].StartCombat(members[start])
            EndIf
            i += 1
        EndWhile
    EndIf
    If waves > 0
        waves -= 1
    EndIf
    nextWave = age + 14.0
EndFunction

Function Victory()
    Float day = Utility.GetCurrentGameTime()
    If eventType == 12
        grudges = 0
    ElseIf eventType == 15
        contractDay = day + 1.0
    ElseIf eventType == 16
        contractDay = 0
    ElseIf eventType == 32
        Game.GetPlayer().AddItem(Vanilla(0x63B44))
    ElseIf eventType == 62
        If revengeFinal
            revengeDay = 0
        Else
            revengeDay = day + 2.0
            Debug.MessageBox("佣兵的密信：两天后首领会亲自带人来收这笔血债。")
        EndIf
        revengeFinal = !revengeFinal
    ElseIf eventType == 64
        If curseFinal
            curseDay = 0
        Else
            curseDay = day + 1.0
            Debug.Notification("白骨化成灰烬，远处的吟唱却没有停止。")
        EndIf
        curseFinal = !curseFinal
    ElseIf eventType == 6 || eventType == 7 || eventType == 8 || eventType == 9 || eventType == 10 || eventType == 61
        grudges += 1
    EndIf
    fatigue = 180.0
    FinishScene()
EndFunction

Function ResolveBattle(Float distance)
    If Living(split, count) == 0
        If Living(0, split) > 0 && distance < 2100.0
            If eventType == 18 && Living(0, 2) > 0
                merchantDay = Utility.GetCurrentGameTime() + 1.0
                Debug.Notification("商人：这份人情我记住了。路上再见！")
            ElseIf eventType == 42 || eventType == 44
                members[0].SetRestrained(False)
                Game.GetPlayer().AddItem(Vanilla(15), 90)
            EndIf
        EndIf
        FinishScene()
    ElseIf Living(0, split) == 0
        FinishScene()
    EndIf
EndFunction

Function Escort(Float distance)
    Actor player = Game.GetPlayer()
    If members[0].IsDead() || distance > 3600.0
        Debug.Notification("你失去了与求援者的联系。")
        FinishScene()
        Return
    EndIf
    If eventType == 38 || eventType == 41
        If player.GetDistance(anchor) >= 1800.0 && distance < 850.0
            escortDone = True
        ElseIf distance > 360.0 && !members[0].IsInCombat() && age >= nextWalk
            Int companion = 0
            While companion < split
                If !members[companion].IsDead() && !members[companion].IsInCombat()
                    members[companion].SendModEvent("WEJourneyWalk", "player", 0.85)
                EndIf
                companion += 1
            EndWhile
            nextWalk = age + 7.0
        EndIf
    Else
        escortDone = True
    EndIf
    If waves > 0 && age >= nextWave && player.GetDistance(anchor) < 2600.0
        Reinforce()
    EndIf
    If escortDone && waves == 0 && Living(split, count) == 0 && !player.IsInCombat()
        If eventType == 38
            player.AddItem(Vanilla(0x3EADE))
        Else
            player.AddItem(Vanilla(15), 150)
        EndIf
        Debug.Notification("旅人平安脱险。")
        FinishScene()
    EndIf
EndFunction

Function SceneTick()
    Actor player = Game.GetPlayer()
    If phase == 3 || player.IsDead() || !player.GetParentCell() || player.GetParentCell().IsInterior() || player.GetWorldSpace() != anchor.GetWorldSpace()
        Return
    EndIf
    Actor lead = members[0]
    Float distance = player.GetDistance(lead)
    Float radius = player.GetDistance(anchor)
    If !warned && radius < 2600.0
        warned = True
        If mode == 4 || mode == 5 || mode == 7 || eventType == 8
            Debug.Notification("路边有人向你招手。")
        Else
            Debug.Notification(WEBook.Hint(eventType))
        EndIf
    EndIf
    If mode == 2
        If eventType == 17 && phase == 0 && (age >= 10.0 || lead.GetDistance(members[split]) < 330.0)
            phase = 1
            Cue(0x10C43F)
            Int soldier = 0
            While soldier < count
                If soldier < split
                    members[soldier].StartCombat(members[split])
                Else
                    members[soldier].StartCombat(lead)
                EndIf
                soldier += 1
            EndWhile
        EndIf
        ResolveBattle(radius)
        Return
    ElseIf phase == 2
        Escort(distance)
        Return
    ElseIf phase == 1
        If mode == 7
            If lead.IsDead() || lead.GetActorValuePercentage("Health") < 0.35 || player.GetActorValuePercentage("Health") < 0.4 || distance > 1800.0
                If !lead.IsDead() && lead.GetActorValuePercentage("Health") < 0.35 && player.GetActorValuePercentage("Health") >= 0.4
                    player.AddItem(Vanilla(15), 100)
                EndIf
                StandDown()
                FinishScene()
            EndIf
            Return
        EndIf
        If (eventType == 32 && Living(0, split) == 0) || ((eventType == 56 || eventType == 58) && lead.IsDead())
            waves = 0
            If eventType == 58
                ClearProp(prop)
                prop = None
            EndIf
        EndIf
        If waves > 0 && age >= nextWave && radius < 2800.0
            Reinforce()
        EndIf
        If waves == 0 && Living(0, count) == 0
            Victory()
        EndIf
        Return
    EndIf
    If mode == 4 || mode == 5 || mode == 7
        If lead.IsDead() || lead.IsInCombat()
            StandDown()
            FinishScene()
        ElseIf !player.IsOnMount() && !player.IsInCombat() && distance <= 440.0 && lead.HasLOS(player)
            TalkScene()
        EndIf
        Return
    ElseIf mode == 6
        If radius < 550.0
            If waves > 0 && (eventType == 50 || Utility.RandomInt(0,1) == 1)
                Reinforce()
            EndIf
            FinishScene()
        EndIf
        Return
    ElseIf eventType == 29
        If distance < 800.0
            lead.Disable(False)
            FinishScene()
        EndIf
        Return
    ElseIf eventType == 34
        If phase == 0 && distance < 850.0
            March(0, 1)
            If !route
                FinishScene()
                Return
            EndIf
            phase = 4
        ElseIf phase == 4 && route && player.GetDistance(route) < 380.0
            If Utility.RandomInt(0,1) == 0
                player.AddItem(Vanilla(0x63B42))
            Else
                Reinforce()
            EndIf
            lead.Disable(False)
            FinishScene()
        EndIf
        Return
    EndIf
    If eventType == 7 && phase == 0 && distance < 1450.0 && !lead.IsDead()
        March(0, 1, 1.0)
        phase = 4
        Return
    EndIf
    If eventType == 7 && phase == 4 && route && player.GetDistance(route) > 700.0 && !lead.IsInCombat() && !lead.IsDead()
        Return
    EndIf
    Float limit = 2100.0
    If mode == 3
        limit = 620.0
        If eventType == 25 || eventType == 27
            limit = 380.0
        EndIf
    ElseIf eventType == 61 || eventType == 13
        limit = 850.0
    EndIf
    If eventType == 7 && phase == 4 && lead.IsDead()
        phase = 1
        Reinforce()
        Return
    EndIf
    If mode == 8 && radius <= 1650.0 && Living(0, count) > 0
        AttackPlayer()
    Else
        WatchApproach(limit)
    EndIf
    If resolved
        phase = 1
        resolved = False
        nextWave = age + 6.0
        If eventType == 7
            Reinforce()
        EndIf
    ElseIf Living(0, count) == 0
        Victory()
    EndIf
EndFunction

Function LeaveScene()
    EndChallenge()
    If eventType == 32 && phase != 3 && warned && Living(0, split) > 0
        curseDay = Utility.GetCurrentGameTime() + 1.0
    EndIf
    If (eventType == 1 || eventType == 6 || eventType == 10) && count > 1 && Living(0,count) == 1 && revengeDay == 0
        revengeDay = Utility.GetCurrentGameTime() + 2.0
    EndIf
    ClearProp(searchPoint)
    searchPoint = None
    engaged = False
    ClearProp(route)
    route = None
    plan = None
EndFunction

Function Categories()
    Int page = 0
    Int answer = 0
    While answer != 8
        Message panel = Game.GetFormFromFile(0xA50+page, "WildernessEncounters.esp") as Message
        If !panel
            Return
        EndIf
        Int first = page * 6
        answer = panel.Show(GroupFlag(first), GroupFlag(first+1), GroupFlag(first+2), GroupFlag(first+3), GroupFlag(first+4), GroupFlag(first+5))
        If answer >= 0 && answer < 6
            Int index = page * 6 + answer
            disabledGroups[index] = !disabledGroups[index]
            If disabledGroups[index]
                Debug.Notification("已关闭此类新事件。")
            Else
                Debug.Notification("已开启此类新事件。")
            EndIf
        ElseIf answer == 6
            page = 1 - page
        ElseIf answer == 7
            disabledGroups = new Bool[12]
            Debug.Notification("已恢复所有类别。")
        Else
            Return
        EndIf
    EndWhile
EndFunction


Float Function GroupFlag(Int index)
    If disabledGroups[index]
        Return 0.0
    EndIf
    Return 1.0
EndFunction

Bool Function IsAmbush()
    Return eventType == 0 || eventType == 6 || eventType == 10 || eventType == 13 || eventType == 61
EndFunction

Bool Function Ranged(Actor who)
    Int weaponType = who.GetEquippedItemType(1)
    Return weaponType == 7 || weaponType == 9 || weaponType == 8 || who.GetEquippedSpell(0) != None || who.GetEquippedSpell(1) != None
EndFunction

Bool Function Separated(Float x, Float y, Int slot)
    Int i = 0
    While i < slot
        Float dx = usedX[i] - x
        Float dy = usedY[i] - y
        If dx*dx + dy*dy < 8100.0
            Return False
        EndIf
        i += 1
    EndWhile
    Return True
EndFunction

Bool Function PlayerTooFar()
    Return anchor.GetWorldSpace() != Game.GetPlayer().GetWorldSpace() || !anchor.GetParentCell().IsAttached() || anchor.GetDistance(Game.GetPlayer()) > 4900.0
EndFunction

Function TrackMovement()
    Actor player = Game.GetPlayer()
    Float dx = player.GetPositionX() - trailX
    Float dy = player.GetPositionY() - trailY
    Float stride = Math.Sqrt(dx*dx + dy*dy)
    travelX = 0.0
    travelY = 0.0
    If stride > 120.0 && stride < 5200.0
        travelX = dx / stride
        travelY = dy / stride
    EndIf
    trailX = player.GetPositionX()
    trailY = player.GetPositionY()
EndFunction

Bool Function FriendlyEscort(Int slot)
    If slot >= split
        Return False
    EndIf
    Return eventType == 4 || eventType == 18 || eventType == 31 || (eventType >= 41 && eventType <= 45)
EndFunction

Function BattleAI()
    Actor player = Game.GetPlayer()
    If player.IsDead() || PlayerTooFar() || !player.GetParentCell() || player.GetParentCell().IsInterior()
        Return
    EndIf
    Int i = 0
    Int lost = -1
    While i < count
        Actor who = members[i]
        If who && !who.IsDead() && who.Is3DLoaded()
            If who.GetCombatTarget() == player && player.IsDetectedBy(who) && who.HasLOS(player)
                lastSight = age
                If searchPoint == None
                    searchPoint = player.PlaceAtMe(Vanilla(0x3B), 1, True)
                Else
                    searchPoint.MoveTo(player)
                EndIf
                i = count
            ElseIf who.GetCombatState() == 2 && !Ranged(who)
                lost = i
            EndIf
        EndIf
        i += 1
    EndWhile
    ; Send one scout only to a witnessed position. Never track the hidden player.
    If lost >= 0 && searchPoint && age - lastSight >= 5.0 && age - lastSight <= 25.0 && age >= nextSearch
        members[lost].SendModEvent("WEJourneyWalk", "search", 0.75)
        nextSearch = age + 12.0
    EndIf
    If moraleChecked || count < 3 || !(eventType == 1 || eventType == 6 || eventType == 8 || eventType == 9 || eventType == 10 || eventType == 12 || eventType == 15 || eventType == 57 || eventType == 62)
        Return
    EndIf
    If members[0].IsDead() || Living(0,count)*2 <= count
        moraleChecked = True
        i = 1
        While i < count
            If !members[i].IsDead() && Utility.RandomInt(0,99) < 45
                members[i].SetActorValue("Confidence", 0.0)
                members[i].EvaluatePackage()
            EndIf
            i += 1
        EndWhile
    EndIf
EndFunction

Function RateParty()
    Actor player = Game.GetPlayer()
    tier = 1
    allies = (Vanilla(0xBCC98) as GlobalVariable).GetValueInt()
    Float health = player.GetActorValuePercentage("Health")
    If terrain
        Float[] rating = WESense.Party(history, health)
        If rating && rating.Length == 2
            tier = rating[0] as Int
            allies = rating[1] as Int
            Return
        EndIf
    EndIf
    If player.GetLevel() < 8 || health < 0.45
        tier = 0
    ElseIf player.GetLevel() >= 25 && allies > 0
        tier = 3
    ElseIf player.GetLevel() >= 15
        tier = 2
    EndIf
EndFunction

Function DifficultyMenu()
    Message panel = Game.GetFormFromFile(0xA52, "WildernessEncounters.esp") as Message
    If !panel
        Return
    EndIf
    If count == 0
        RateParty()
    EndIf
    Int choice = 0
    While choice >= 0 && choice < 3
        choice = panel.Show(adaptive as Float, elites as Float, tier, allies, terrain as Float)
        If choice == 0
            adaptive = !adaptive
        ElseIf choice == 1
            elites = !elites
        ElseIf choice == 2
            history = 0.0
        EndIf
    EndWhile
EndFunction

Function Trial(Int kind)
    If !terrain && (kind == 3 || kind == 4)
        Debug.Notification("嗜血和瞬影测试需要 WildernessSense。")
        Return
    EndIf
    If kind < 1 || kind > 10 || count > 0 || busy || speaking || !Outdoors()
        Debug.Notification("请在野外空闲时指定词缀编号 1～10。")
        Return
    EndIf
    testAffix = kind
    Begin(0)
    If count == 0
        testAffix = 0
        Debug.Notification("附近没有合适的伏击位置。")
    EndIf
EndFunction

String Function TitleFor(Int kind)
    If kind == 1
        Return "狂暴"
    ElseIf kind == 2
        Return "铁壁"
    ElseIf kind == 3
        Return "嗜血"
    ElseIf kind == 4
        Return "瞬影"
    ElseIf kind == 5
        Return "雷霆"
    ElseIf kind == 6
        Return "复生"
    ElseIf kind == 7
        Return "统御"
    ElseIf kind == 8
        Return "分裂"
    ElseIf kind == 9
        Return "极寒"
    EndIf
    Return "不屈"
EndFunction

Function StartChallenge()
    If measuring || !(eventType == 0 || eventType == 6 || eventType == 9 || eventType == 10 || eventType == 12 || eventType == 15 || eventType == 16 || eventType == 53 || eventType == 54 || eventType == 55 || eventType == 57 || eventType == 59 || eventType == 61 || eventType == 62)
        Return
    EndIf
    measuring = True
    fightStart = age
    startHP = Game.GetPlayer().GetActorValuePercentage("Health")
    lowHP = startHP
    Int chance = 12
    If adaptive
        chance = 5 + tier * 6
        If tier == 0
            chance = 0
        EndIf
    EndIf
    If !trialScene && (!elites || Game.GetPlayer().GetLevel() < 8 || Utility.RandomInt(1,100) > chance)
        Return
    EndIf
    Int i = 0
    While i < count && !champion
        If members[i] && !members[i].IsDead()
            champion = members[i]
        EndIf
        i += 1
    EndWhile
    If !champion
        Return
    EndIf
    affix = Utility.RandomInt(1,10)
    If trialScene
        affix = testAffix
    ElseIf (affix == 7 && count == 1) || (!terrain && (affix == 3 || affix == 4))
        affix = 2
    EndIf
    String label = "【" + TitleFor(affix) + "】" + champion.GetDisplayName()
    champion.SetDisplayName(label, True)
    Debug.Notification("精英现身：" + label)
    bonus = 0.0
    triggered = False
    paid = False
    nextProc = age + 4.0
    If affix == 2
        champion.ModActorValue("DamageResist", 180.0)
    ElseIf affix == 3 && terrain
        WESense.Track(champion)
    EndIf
EndFunction

Function ChallengeTick()
    Actor player = Game.GetPlayer()
    If player.IsDead() || PlayerTooFar() || !player.GetParentCell() || player.GetParentCell().IsInterior()
        Return
    EndIf
    Float hp = player.GetActorValuePercentage("Health")
    If hp < lowHP
        lowHP = hp
    EndIf
    If champion && !paid
        If champion.IsDead()
            EliteDeath()
        ElseIf champion.Is3DLoaded()
            EliteAction(player)
        EndIf
    EndIf
    If living(0,count) == 0 && (eventType == 0 || waves == 0)
        EndChallenge()
    EndIf
EndFunction

Function EliteDeath()
    If affix == 6 && !triggered
        triggered = True
        champion.Resurrect()
        If !champion.IsDead()
            champion.RemoveFromAllFactions()
            champion.SetCrimeFaction(None)
            champion.AddToFaction(SideA)
            champion.IgnoreFriendlyHits(True)
            champion.SetActorValue("Aggression", 1.0)
            champion.DamageActorValue("Health", champion.GetActorValue("Health") * 0.55)
            champion.StartCombat(Game.GetPlayer())
            Debug.Notification("复生者再次站了起来。")
            Return
        EndIf
    EndIf
    paid = True
    If terrain && affix == 3
        WESense.Track(None)
    EndIf
    If !trialScene
        champion.AddItem(Vanilla(15), 35 + tier * 15, True)
        champion.AddItem(Vanilla(0x63B45), 1, True)
    EndIf
    If affix == 8
        Int remaining = 2
        While remaining > 0 && count < members.Length
            spawningFragment = True
            Actor fragment = Spawn(Wolves, count, 0)
            spawningFragment = False
            If fragment
                fragment.SetScale(0.65)
                fragment.Enable(False)
                fragment.StartCombat(Game.GetPlayer())
            EndIf
            remaining -= 1
        EndWhile
    EndIf
EndFunction

Function EliteAction(Actor player)
    Float ratio = champion.GetActorValuePercentage("Health")
    If affix == 1
        Float desired = (1.0 - ratio) * 0.55
        champion.ModActorValue("AttackDamageMult", desired - bonus)
        bonus = desired
    ElseIf affix == 10
        If !triggered && ratio < 0.32
            triggered = True
            bonus = 320.0
            nextProc = age + 7.0
            champion.ModActorValue("DamageResist", bonus)
            (Vanilla(0x5AD5C) as Spell).Cast(champion, champion)
        ElseIf bonus > 0 && age >= nextProc
            champion.ModActorValue("DamageResist", 0.0 - bonus)
            bonus = 0.0
        EndIf
    ElseIf age >= nextProc && champion.IsInCombat()
        If affix == 3 && terrain && WESense.Consume(champion)
            champion.RestoreActorValue("Health", 12.0)
            nextProc = age + 3.0
        ElseIf affix == 7
            Int i = 0
            While i < count
                If members[i] != champion && !members[i].IsDead() && members[i].IsInFaction(SideA) && members[i].GetDistance(champion) <= 900.0
                    members[i].RestoreActorValue("Health", 15.0)
                    members[i].RestoreActorValue("Stamina", 25.0)
                EndIf
                i += 1
            EndWhile
            nextProc = age + 9.0
        ElseIf champion.GetCombatTarget() == player && player.IsDetectedBy(champion) && champion.HasLOS(player)
            Float range = champion.GetDistance(player)
            If affix == 4 && terrain && range > 1500.0
                Float angle = player.GetAngleZ() + player.GetHeadingAngle(champion)
                Float[] spot = WESense.Ground(player, 860.0 * Math.Sin(angle), 860.0 * Math.Cos(angle), False)
                If spot && spot.Length == 3 && !champion.IsDead() && champion.GetWorldSpace() == player.GetWorldSpace()
                    champion.MoveTo(player, spot[0], spot[1], spot[2], False)
                EndIf
                nextProc = age + 14.0
            ElseIf range < 1800.0 && (affix == 5 || affix == 9)
                Int spellID = 0x2DD29
                If affix == 9
                    spellID = 0x2B96C
                EndIf
                (Vanilla(spellID) as Spell).Cast(champion, player)
                nextProc = age + 10.0
            EndIf
        EndIf
    EndIf
EndFunction

Function EndChallenge()
    If measuring && !trialScene && adaptive
        Float duration = age - fightStart
        Float damage = startHP - lowHP
        If duration >= 45.0 || damage > 0.4
            history = history*0.6 - 7.0
        ElseIf duration < 15.0 && damage < 0.15 && Living(0,count) == 0
            history = history*0.6 + 4.0
        Else
            history = history*0.6
        EndIf
    EndIf
    If terrain && affix == 3
        WESense.Track(None)
    EndIf
    measuring = False
    champion = None
    affix = 0
    testAffix = 0
    trialScene = False
EndFunction
