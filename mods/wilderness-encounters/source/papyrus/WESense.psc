Scriptname WESense Hidden

Int Function Request(ObjectReference marker, Float dx, Float dy, Bool hiddenSpot) Global Native
Float[] Function Poll(Int ticket) Global Native

Float[] Function Ground(ObjectReference marker, Float dx, Float dy, Bool hiddenSpot) Global
    Float[] point
    Int ticket = Request(marker, dx, dy, hiddenSpot)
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
