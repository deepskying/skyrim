Scriptname WESense Hidden

Int Function Request(ObjectReference marker, Float dx, Float dy, Bool hiddenSpot, Bool closeCombat) Global Native
Float[] Function Poll(Int ticket) Global Native

Float[] Function Ground(ObjectReference marker, Float dx, Float dy, Bool hiddenSpot, Bool closeCombat = False) Global
    Float[] point
    Int ticket = Request(marker, dx, dy, hiddenSpot, closeCombat)
    Int tries = 0
    While tries < 10
        Utility.Wait(0.035)
        point = Poll(ticket)
        If point == None || point.Length != 1
            Return point
        EndIf
        tries += 1
    EndWhile
    Return None
EndFunction

Int Function Assess(Float history, Float health) Global Native
Function Track(Actor source) Global Native
Bool Function Consume(Actor source) Global Native

Float[] Function Party(Float history, Float health) Global
    Int ticket = Assess(history, health)
    Int tries = 0
    While tries < 10
        Utility.Wait(0.035)
        Float[] values = Poll(ticket)
        If values == None || values.Length != 1
            Return values
        EndIf
        tries += 1
    EndWhile
    Return None
EndFunction
