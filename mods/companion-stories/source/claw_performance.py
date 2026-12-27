"""Cues use zero-based offsets inside a scene, never generated FormIDs."""
SAD, HAPPY, SURPRISE, PUZZLED = 4, 5, 6, 7

# Entries without a prefix can also address the opening line of solo variants.
OPENING = {
    HAPPY: "Money Dead Simple Hint Remember Counter Legend Strong TwoNames Teach Thane Keep Grumble Paper Welcome Warm Linger GoodTeacher Breakfast KnowWhat WaitOutside Excited Kind AllFine HowLong NoBow HornTaleEnd TrustNow Without HappyToo ThreeFriends OneDay",
    PUZZLED: "Craft Job Worried Sound Read Odds Feeling Difficult Inside NameCall Load Tablet Cold Gift AskHim Six Mist Jurgen Raise Pillars Message FriendName Guess GateAgain FirstTrust Pardon Expected Pressure HornTale",
    SURPRISE: "Wall Ash Pulse Called Village Steps Sprint Footprint EasyWord Hands EmptyHand ReturnedHorn Greeting Again437",
    SAD: "Afraid Space StillMe NightPrivate Duty Ordinary StayNight Honest MustGo Relieved WhyStay Tested WhatAboutYou NotFond",
}
# Specify the expression of the speaker and the listening companion independently.
# A dash keeps the face neutral. A listener cue also turns their gaze to the speaker.
CUES = {
    "Job": "1:p 2:hs 3:-p", "Money": "0:hh 1:ph", "Web": "0:-s",
    "Wall": "0:ss 1:ps 3:-p", "Remember": "1:hp", "Shout": "1:ph 3:hp 4:ph 5:hh",
    "Pulse": "0:-s 1:p", "Strong": "0:sp 1:-s 2:d", "Afraid": "0:d 1:-d",
    "Practice": "1:ps 3:ps 4:-p", "Teach": "0:sh 1:hh 2:ph 3:h",
    "Called": "0:ss 2:p", "Grumble": "0:hp 1:ph 2:hh 3:ph",
    "Steps": "1:p 3:ph 5:hp 7:hs 8:ph", "Spoil": "0:ph 1:hp 2:dh",
    "Defend": "0:h 2:hp 3:ph", "Snow": "2:p 3:-s 4:p",
    "Gifted": "1:ph 2:d 4:p 6:-p 9:hp 10:dh",
    "Hands": "1:h 3:p 4:-p 7:p 8:p 9:d 10:h 11:hh 12:ph 14:hh 16:dh",
    "BarrowAgain": "1:h 2:ph 4:-h 5:hp", "Jurgen": "4:sp 5:p 6:h 7:hh",
    "Necros": "1:ps 2:s 3:p 4:hp", "Raise": "4:h 5:p 6:hh",
    "Pillars": "2:-p 3:p 4:-h 5:h", "RushIdea": "2:ph",
    "StopWall": "1:hp 2:sh 4:ph", "Beyond": "0:h 1:ph",
    "SawWhat": "2:p 3:-h 4:hh 5:h 6:ph", "FireTiles": "2:h 4:p 6:-s 7:p",
    "Pebble": "1:p 3:sh 4:-h 5:sh 7:hp 8:p 10:h 11:-s 12:p 13:-s 14:hp",
    "EmptyHand": "0:sp 1:p 2:s 4:-s 6:sp", "FriendName": "0:hp 1:p",
    "Guess": "3:-p 4:p 5:-s 6:p", "Friends": "0:sh 1:hh", "Wrong": "1:h 2:hp 3:p 4:hh",
    "InnPlan": "1:p 3:p 4:h", "FreezeFirst": "2:hp 3:ph",
    "ReturnedHorn": "0:sp 2:p", "GateAgain": "1:ph 2:p 3:hp",
    "FirstImpression": "2:p 4:p", "FirstTrust": "0:hp 1:p 2:h", "TrustNow": "1:hh 2:h",
    "ClimbAgain": "0:p 2:p 3:h 4:p 5:-s 6:ph", "Again437": "0:ph 1:hh",
    "FromSide": "0:hs 1:s 2:hh", "Greeting": "0:-p 1:p", "Pardon": "0:ph 2:hh 3:ph",
    "Relieved": "0:d 1:-d", "Proud": "0:h 1:hh", "NoIdea": "0:h 1:hh",
    "SameAsEver": "0:p 1:hh", "Without": "0:p 1:hh 2:h",
    "RealFriends": "1:p 3:h 4:sh 5:hh 7:p 9:hh 10:h 11:hh 12:ph 13:hh",
}

def performance(groups, owners):
    talking, listening = {}, {}
    faces = dict(zip("dhsp",(SAD,HAPPY,SURPRISE,PUZZLED)))
    for emotion, names in OPENING.items():
        for beat in names.split():
            assert any(b==beat for _,b in owners.values()),beat
            for scene,(team,b) in owners.items():
                if b==beat:
                    talking[groups[scene][0]]=(emotion,18)
    for scene, entries in CUES.items():
        assert owners[scene][0]==3
        for entry in entries.split():
            index, pair = entry.split(":")
            key=groups[scene][int(index)]
            if pair[0]=="-":
                talking.pop(key,None)
            else:
                talking[key]=(faces[pair[0]],22)
            if len(pair)>1:
                listening[key]=faces[pair[1]]
    return talking,listening
