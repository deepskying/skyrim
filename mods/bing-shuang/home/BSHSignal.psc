Scriptname BSHSignal extends ObjectReference

Int pulse
Bool speaking
Sound ring
Actor player

Function BeginSignal()
    player = Game.GetPlayer()
    pulse=0
    speaking=true
    ring=Game.GetForm(0x36514) as Sound
    MoveTo(player,0,0,70)
    EnableNoWait()
    RegisterForSingleUpdate(0.1)
EndFunction

Event OnUpdate()
    If player.IsInCombat() || player.IsSneaking() || player.IsDead() || pulse>=180 || (pulse>=67 && !speaking)
        StopTranslation()
        DisableNoWait()
        return
    EndIf
    If (pulse==0 || pulse==3) && ring
        Int soundId=ring.Play(player)
        Sound.SetInstanceVolume(soundId,0.24)
    EndIf
    Float yaw = player.GetAngleZ()
    Float a = yaw + 42 + 8*Math.Sin(pulse*9)
    Float px = player.X + 78*Math.Sin(a)
    Float py = player.Y + 78*Math.Cos(a)
    Float pz = player.Z + 107 + 6*Math.Sin(pulse*14)
    TranslateTo(px,py,pz,0,0,pulse*8.0,490.0,180)
    pulse+=1
    RegisterForSingleUpdate(0.18)
EndEvent

Function FinishComment()
    speaking=false
EndFunction
