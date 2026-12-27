Scriptname CompanionCore Hidden

Bool Function Acquire(Int channel, Int priority) Global Native
Function Release(Int channel) Global Native
Actor Function Resolve(String role) Global Native

Function Remember(Int slot, Int value) Global
    If slot>=1 && slot<=16
        (Game.GetFormFromFile(0x800+slot,"CompanionCore.esm") as GlobalVariable).SetValue(value)
    EndIf
EndFunction

Int Function Recall(Int slot) Global
    If slot>=1 && slot<=16
        return (Game.GetFormFromFile(0x800+slot,"CompanionCore.esm") as GlobalVariable).GetValue() as Int
    EndIf
    return 0
EndFunction

Function React(Actor listener,Int expression,Int strength) Global
    If listener && listener.Is3DLoaded() && !listener.IsInCombat() && !listener.IsDead()
        listener.SetExpressionOverride(expression,strength)
    EndIf
EndFunction

Function Reset(Actor listener,Actor looking,ObjectReference marker) Global
    If listener
        listener.ClearExpressionOverride()
    EndIf
    If looking
        looking.ClearLookAt()
    EndIf
    If marker
        marker.Delete()
    EndIf
EndFunction

ObjectReference Function Glance(Actor who,Float angle,Float distance,Float height) Global
    Float yaw=who.GetAngleZ()+angle
    ObjectReference mark=who.PlaceAtMe(Game.GetForm(0x3B),1,false,true)
    If mark
        mark.MoveTo(who,Math.Sin(yaw)*distance,Math.Cos(yaw)*distance,height,false)
        mark.EnableNoWait()
        who.SetLookAt(mark)
    EndIf
    return mark
EndFunction
