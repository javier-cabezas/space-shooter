# Story: The Ninth

This file is the story of record. It replaces *Collateral* (PRs 20 to 23), which Javier dropped
after playing it on 2026-12-22 for a squadron of pilots and the rival aces who hold the lanes.
**Built so far:** Tryouts, the first mission, with its briefing, debrief and radio, and the
portraits of Hale, Tanaka, Bear, Wren and Kane. The other five missions in the game still carry the
old story until campaign step 5 rewrites them. The dialogue is in `src/game/story.cpp`. The order
things are built in is under "Campaign" in [`docs/PLAN.md`](../PLAN.md). Rules for pilots, parts and
loot stay in [`RPG.md`](RPG.md); when a story step changes them, that file changes in the same PR.

## In short

You are the new pilot of the Ninth Squadron, the last one left of nine. Eight famous aces hold the
eight lanes of the Reach, and every one of them hates your commander, Marcus Hale. They have a
reason. Twelve years ago, on the last night of the war, Hale turned his squadron around and the
other eight did not come home. You take the lanes back one ace at a time, and find out what he tried
to tell them in the four seconds before his radio was cut.

**The question:** what is a win worth if you come home alone?

**The answer the story argues for:** nobody can promise to bring everyone back. You can promise to
go back for them.

**The tone:** a squadron comedy with something serious under it. The jokes come from people who know
each other too well, and from villains who mean every word. Regions 5 and 6 go quiet on purpose.

## The world

**The Reach** is eight lanes at the edge of settled space. Everything the towns there eat, breathe
and burn comes down a lane, so whoever holds one holds the towns on it.

**The Board** ranks every pilot alive. The top eight are the aces, and each has a lane, a flagship
and as many war machines as they care to run. They charge the towns for protection, mostly from each
other. Beat an ace in a fair fight and the lane is yours. Nobody has managed it in twelve years.

These facts explain things the player already does:

| In the game | In the story |
| --- | --- |
| You are shot down and try again | Ships break up and cockpits do not. Bear tows you home, and has opinions about it |
| Any beaten mission can be replayed | The machines come off a production line. The lane needs flying again tomorrow |
| Ordinary enemies are machines, villains are people | The war was won by machines that fly themselves. The aces only tell them where |
| Beaten aces come back | They eject too, and some of them have nowhere else to eat |
| Traders take salvage, not money | Dov will take anything he can weigh |
| Parts come from combat and from traders | Wren can rebuild anything you bring her. She cannot make it from nothing |
| Loot is better in later regions | The higher the ace, the better the machines |

### The Board notice

The result screen prints a notice after every mission: what you are wanted for, and what it adds to
your bounty.

- `SHOWING OFF WITHOUT A LICENCE. 310.`
- `LITTERING. ONE WHOLE SHIP. 240.`
- `RESISTING A COMPLIMENT. 400.`

It never blocks anything and never has to be paid. The bounty is a score the rest of the crew are
jealous of. Tanaka compares it with hers, which is nothing, because the Board thinks she is dead.

One person writes every notice by hand, the Board's announcer, Odette Finch. From region 5 they stop
being about crimes.

- Region 5: `NO CHARGE TODAY.`
- Region 6: `WITHHOLDING EVIDENCE. NOT YOU. ME.`
- Region 8: `LEAVING THE CHANNEL OPEN. MINE. GLADLY.`

### Your rank

You start 912th. Every first win in Victory Lane moves you up, and beating Kane makes you ninth.
There it stops, for the rest of the game. The Board does not say why. The seats above you were never
won by counting kills: each ace flew with the squadron of the same number, and is the last of it.
From region 2 a beaten ace's row on the Board reads `VACANT`.

## The secret history

What really happened, so that every mission can be written against it.

1. The war over the lanes lasted nine years. Nine squadrons of twelve fought it, under **General
   Edmund Thorne**. By the end he had a fleet of machines that could finish it in a night. They had
   one fault: they fired on anything with a person in it.
2. Twelve years ago he sent all nine squadrons to **Lantern**, a station in the ice, to hold the
   enemy fleet in place. He led the First himself, because he would not send them without him. He
   did not tell anyone what was coming. At 21:12 he turned for home alone. At 21:13 the machines
   launched, on both sides at once. The war was over by morning, and it has not come back.
3. At 21:14 **Marcus Hale** saw that the machines had no friendly lights. He asked, and was ordered
   forward. He turned the Ninth around and called the others: `NINTH IS TURNING BACK. THE MACHINES
   CAN'T TELL US APART. ALL SQUADRONS, TURN NOW.`
4. The controller that night, **Odette Finch**, was ordered to close the channel. She did, after
   four seconds. What eight squadrons heard was `NINTH IS TURNING BACK.`
5. **Viktor Kane**, eleven years on Hale's wing, had already broken formation to chase an enemy ace.
   The Eighth was a pilot short that night, so he made up their twelve, and came back without them.
6. Eight squadrons went on, 96 pilots. Eight came back, one from each. Thorne told the others that
   Hale had run, that the hole he left broke the line, and that this killed their friends. It was
   the truth about somebody, only not about Hale. Then he gave each of them a lane and a seat on the
   Board. Six of them believed him, and still do.
7. So there are 88 names on the memorial. One is **Kira Tanaka**, of the Fifth. Her leader saw her
   burn, reported her dead and flew home. **Tomas Okoro**, in a rescue tug nobody had sent, found
   her in the ice nine hours later.
8. **Rosalind Ellis**, who led the Second, knew what she had seen. Thorne did not threaten her. He
   asked after her daughter, by name. She took the seat and has not spoken in public since. The
   Ellises had been a flying family, and Wren was told that hers had died at Lantern.
9. The rest of the Ninth came home, and left Hale one by one, because nobody would drink with a pilot from
   the Ninth. Bear and Tanaka joined because they had nowhere they would rather be. Neither has told
   him what they know, and Hale never told them what people say about him, because he is not sure it
   is wrong. He had four seconds and spent them on the wrong half of the sentence. Ever since, he
   says the important word first.
10. Thorne has carried it too, and drew the other conclusion. If nobody flies, nobody is ever left
    out there. The machines are almost ready to hold the lanes alone, and the aces have only been
    keeping the seats warm.

**Clues to plant early,** so the twists are fair but not obvious:

| Region | Clue | How it passes at the time |
| --- | --- | --- |
| 1 | Hale always puts the important word first | A commander's habit |
| 1 | Wren finds two perfectly matching wings in a scrapyard, and it is not the first time | She is good at finding things |
| 1 | You reach ninth and stop | The Board is petty |
| 1 | The Board will not give Tanaka a bounty | It drives her mad, which is funny |
| 1 | Wren keeps making the numbers on Hale's instruments bigger | Old man, old ship |
| 2 | Grice's collection has a name on every part, and all the oldest come from one squadron | A collector's order |
| 2 | Some of those parts have holes in them that Bear says are the wrong size, and he changes the subject | Bear is hungry |
| 3 | Pym's log has the first ship lost at 21:13 and Hale turning at 21:14 | Pym calls it an error, and it bothers him |
| 3 | The channel closes four seconds after Hale speaks | Old radios |
| 3 | One ship in the log turned at 21:12, and its name is cut out of the page | Pym is furious about the page |
| 4 | The statue of Lieutenant Tanaka has the wrong nose | Tanaka says so before anyone has read the plaque |
| 4 | Thorne asks Wren if the wings fitted | He seems to remember everybody |
| 5 | Kovar logs a ship that visits the wrecks once a year and leaves flowers for the living | A mistake in the log |
| 5 | The wanted notice has no crime on it | You have other things on your mind |

## Cast

| Character | Who | Wants | Flaw | Secret | Where they end up |
| --- | --- | --- | --- | --- | --- |
| You | A pilot you name, the Ninth's rookie | To be good enough to stay | Says yes before asking what | None. You are the only one | Gives the speech to the next rookie |
| Commander Marcus Hale, 58 | Leads the Ninth | Everyone home | Carries it alone, and calls that duty | What he said in the four seconds. His eyes are going | On your wing |
| Kira Tanaka, 37 | Best shot in the Reach | To be counted | Turns everything into a score so she need not feel it | She is one of the 88 | Leads the Fifth |
| Tomas "Bear" Okoro, 45 | Flies the heavy gunship and the tow line | Everybody fed and accounted for | Laughs things off for other people's sake | He pulled in the wrecks at Lantern and has known the holes were wrong for twelve years | Says it out loud, in front of everyone |
| Wren Ellis, 26 | Flight engineer | Every ship back in one piece | Worries about ships because it is easier than people | None she knows of. Somebody has been leaving her parts for years | Flies one of the ships she fixes |
| Dov Marchetti, 55 | Trader, owner of the landing pads | To be owed favours by both sides | Will not choose | He sells Thorne the parts for the machines | Chooses |
| Odette Finch, 60 | The voice of the Board | To read out one true thing | Does as she is told, beautifully | She closed the channel, and kept the tape | Opens it |

### The aces

Eight human villains, one to a region. Each has a face, a voice, a flagship and an honest grudge
against Hale. **General Thorne is the main one.** Beating an ace never kills them, and what they do
next is half the story.

| Ace | Region and flagship | Wants | Underneath | What becomes of them |
| --- | --- | --- | --- | --- |
| Viktor "Victory" Kane, 48, the Eighth | 1, the Victory | To be admired, chiefly by Hale | He broke formation, and has blamed Hale ever since so as not to blame himself | Turns up at the Perch for dinner and never quite leaves. Your worst wingman and, by region 8, not your worst friend |
| Philippa "Magpie" Grice, 62, the Seventh | 2, the Broker | One piece of every ship she beats | It began with the wrecks of her own squadron. If she has a part of somebody they are not all gone | Gives the pieces back, labelled |
| Otto "Metronome" Pym, 57, the Sixth | 3, the Gate | Everything on time | He counted his squadron out and then counted for nine hours. He has not stopped | His log is the first proof. He corrects the record, which hurts him more than losing |
| Celeste Amari, 44, the Fifth | 4, the Encore | To be loved by strangers | Every night on stage she tells how brave Lieutenant Tanaka died. She left her there | Meets Tanaka. Finishes the show with the true version |
| Ilse Kovar, 53, the Fourth | 5, the Dredge | To have guarded something worth guarding | Twelve years alone with 88 graves, keeping people out as ordered. She was never told what the order hid | Opens the field. In region 8 she cuts you a lane through the ice |
| Lucasta Hale, 55, the Third | 6, the House Edge | To win once more against Marcus | She was married to him. He turned back and she flew on, and she has never asked him why, because he might answer | Hears the whole tape. Does not forgive him. Saves him a seat |
| Rosalind Ellis, 54, the Second | 7, the Quiet | Her daughter left alone | She bought Wren's safety with silence and has watched her grow up through a telescope | Comes home, and is given a list of jobs |
| **General Edmund Thorne, 67, the First** | 8, the Lantern | That nobody is ever left out there again | He is the one who turned back and left them. He gave Hale the blame because he could not carry it | Depends on the ending |

**Thorne agrees with this story, and that is what makes him dangerous.** He counts the ones who did
not come home, like Hale does. He knows all 88 names and their children's birthdays. He did the sum,
ninety-six against another nine years, and then could not stay to be part of it. Now he has a better
sum, where nobody flies at all. He is kind, he is grateful, and he retires people for their own
good.

**He is in the story from the start:** a telegram of congratulations in region 1, a promotion you
did not ask for in region 2, a friendly voice on Pym's gate in region 3, the medal in region 4, the
order not to look in region 5, the man who has Hale in region 6, and the ceremony in region 7.

**Finch is not the villain.** She is the voice against you for five regions because she reads what
she is given. The one thing she ever kept back is the tape.

### How each one talks

Every voice has one rule, so a line is recognisable without a portrait.

| Voice | Rule | Samples |
| --- | --- | --- |
| Hale | The important word first. Never raises his voice | `LEFT. I'LL EXPLAIN WHEN YOU'RE ALIVE.` / `DINNER'S AT SIX. THAT'S AN ORDER. SO IS COMING BACK FOR IT.` |
| Tanaka | Keeps score of everything | `THAT'S FOURTEEN. YOU HAVE NINE AND A HALF. BEAR HELPED.` / `SECOND HELPING. I'M WINNING.` |
| Bear | Finds the good side of being shot at | `THEY'VE STOPPED MISSING. IT'S NICE TO SEE PEOPLE IMPROVE.` / `ONLY ONE WING ON FIRE. PLENTY.` |
| Wren | Reports the fault, then says it is fine | `THE LEFT GUN IS OFF BY A DEGREE. IT'S FINE. AIM WRONG BY A DEGREE.` / `THAT LIGHT MEANS NOTHING. PLEASE TELL ME IF IT BLINKS.` |
| Kane | Everything has his name on it | `YOU'RE FLYING IN KANE'S LANE, UNDER KANE'S MOON. WIPE YOUR FEET.` / `I LET YOU WIN. IT TOOK EVERYTHING I HAD.` |
| Dov | Answers with a price | `FOUR HUNDRED. FIVE IF YOU ASK WHERE IT CAME FROM. THREE IF YOU DON'T.` |
| Finch | Official notices, until they slip | `THE BOARD REGRETS TO ANNOUNCE THAT YOU ARE DOING WELL.` / `THIS IS A RECORDED MESSAGE. IT ISN'T. HELLO.` |
| Grice | Picks out what she will keep | `I'LL HAVE THE LEFT WING. IT NEVER SUITED YOU.` / `STAY STILL, DEAR. I DON'T WANT IT SCRATCHED.` |
| Pym | Counts | `EIGHT. NINE. YOU ARE EARLY. PLEASE GO BACK AND BE SHOT ON TIME.` |
| Amari | Speaks to the audience, never to you | `THANK YOU, THANK YOU. AND A BIG HAND FOR THE WRECKAGE.` / `THEY LOVE YOU. DON'T LET IT GO ON TOO LONG.` |
| Kovar | Log entries, for nobody | `DAY 4,390. VISITOR. SHOT AT VISITOR. FEEL BETTER.` |
| Lucasta | Quotes the odds and flatters you | `FOUR TO ONE YOU DON'T SEE THE TURN. LOVELY SHIP. SHAME.` / `TELL MARCUS HE STILL FLIES LIKE HE'S PARKING.` |
| Rosalind | Hardly speaks, and only about your engine | `YOUR LEFT INTAKE IS RATTLING. HAVE IT SEEN TO.` |
| Thorne | Congratulates you. Every threat is a promotion | `WELL FLOWN. I'M MOVING YOU TO A DESK.` / `MARCUS, YOU'VE DONE ENOUGH. I MEAN THAT AS AN ORDER.` / in region 8, when the rule breaks: `SIT DOWN. ALL OF YOU. I AM TRYING TO SAVE YOUR LIVES.` |

### Rules for the comedy

Sixty hours is a long time to stay funny, so the jokes have limits.

- One joke per exchange, and then somebody wants something.
- The jokes come from two people rubbing against each other, not one person doing their bit alone.
- A joke is never repeated. A running gag has to change each time it comes back.
- Nobody jokes about Lantern except the people who were there.
- Nobody jokes in the last mission of regions 4 to 7.
- The villains are funny because they are sincere. Thorne is never the butt of a joke until region
  8.
- When a character stops using their rule, something is wrong. That is the signal to the player.
- Your pilot answers with one of two short replies. Neither is ever the wrong one.

**Gags that change as they go:** Tanaka's score against yours. The statue's nose. Kane's name on
things, until it is on something he gives away. What Bear is eating. Hale's speech, which you hear
for the first time in Tryouts and give yourself in the last scene.

## Endings

The climax is the same for everyone. Thorne has invited every pilot in the Reach to Lantern for the
anniversary, and releases the machines, to ground them for good. This time Finch holds the channel
open. It is yours, and nine squadrons are listening. The player picks the first words, and the whole
field turns.

Thorne is beaten and alive. What is left is the question of what to do with the machines, the truth
and the Board. Each ending gives something real and costs something real.

- **Read it out.** Finch broadcasts the tape and the machines are switched off. Hale's name is
  cleared and 88 families know. *The price:* the war's peace was signed on that night's victory. The
  other side reads the tape too, the treaty falls, and the lanes have to be flown by hand, by tired
  people, for years. *Thorne* stands trial, and answers every question truthfully. Always available.
- **Take the seat.** You become First, and the machines answer to you. The lanes are safe by the
  evening and nobody has to be left out there. *The price:* you never fly again, and the truth stays
  in your desk drawer. The map screen moves from the Perch to Thorne's office. The crew visits when
  it can. *Thorne* retires to a garden and writes to say you are doing well. Always available.
- **Nine squadrons.** No Board, no seats. The aces each rebuild the squadron they lost, and teach
  recruits what they should have been told. The tape goes to the families first, by hand. *The
  price:* the crew. Tanaka takes the Fifth, Bear the rescue wing, and Wren goes with her mother to
  the Second. The mess at the Perch has one table laid. Then a rookie walks in, and the speech is
  yours: `THIS IS THE NINTH. THERE ARE EIGHT OTHERS.` *Thorne* teaches navigation, and every class
  begins with 88 names. It opens if you finished six of the eight missions marked **Wing** below,
  which is how the aces learn to trust you.

Each ending closes with one short flight of its own, on top of the 120. After any ending every
mission stays open, with the crew's lines changed to match.

## The eight regions

Each region has 15 missions: five story, one boss, five about characters, three contracts and one
hidden. The kinds in the second column are explained under "Mission kinds".

One of the five character missions in regions 2 to 6 belongs to the companion of your pilot's class,
marked **Class** below and listed under "Class missions". So a pilot's map has 120 missions, and the
game holds 135.

A region's boss opens after 10 of its other 14 missions. In two regions the ten must include what
the boss follows from: The Turn and Hers to Tell in region 6, and Four Seconds in region 8. Region 5
has its own order, explained there.

### 1. Victory Lane

*A cratered moon with one man's name on it.* You learn to fly, meet the squadron, and take your
first lane.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Tryouts | Waves | Ten waves of Kane's raiders. You are in, and there is a price on you |
| **Story:** Home Field | Defend | Kane goes for the Perch while Wren has half of it in pieces on the floor |
| **Story:** Special Delivery | Catch | Dov drops supplies on the move. The red ones are from Kane, with his compliments. Do not catch those |
| **Story:** Bring It Back | Tow | Tow Bear home, for once. He gives directions |
| **Story:** Name in Lights | Crack | Take down the forty-metre sign that powers Kane's defences, letter by letter |
| **Boss:** Victory Lap | Boss | Kane in the Victory. He has invited people |
| **Character:** The Empty Table | Catch | **Wing.** The mess is laid for nine squadrons. Bring back the plates Kane took when he left |
| **Character:** Keeping Count | Race | Tanaka wants to know exactly how much better she is |
| **Character:** Sunday Lunch | Escort | Get Bear's shopping home. He is flying it himself and will not go round |
| **Character:** Both Wings | Defend | Wren is outside with a welder, and will not come in for a raid. She has nearly finished |
| **Character:** Hale's Hour | Quiet | He flies out alone each week and switches off the radio. Follow him |
| **Contract:** Fill Her Up | Hold | Two fuel rings and a crowd |
| **Contract:** Fan Club | Waves | Everything fires twice as fast, you included |
| **Contract:** Late for Dinner | Race | Be through the lane before Kane shuts it, and before Bear starts |
| **Hidden:** The Ninth Seat | Chase | Someone has been leaving parts at the scrapyard. They are much faster than you |

*Turn:* the Board makes you ninth. Kane, being towed: `ASK HIM ABOUT LANTERN.`

### 2. The Boneyard

*A ringed giant, and the ring is ships.* Everything lost in the war drifted here. Magpie Grice knows
whose it all was.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Finders | Quiet | Photograph three wrecks without waking what sleeps in them |
| **Story:** Stripped | Bare | Grice has your parts. Start on stock and win them back in flight |
| **Story:** The Label | Tow | Bring in a wing with a name on it. Hale knows the name |
| **Story:** Fair Swap | Catch | Kane tries to buy back his own tail fin while you steal it |
| **Story:** Read the Wall | Hold | Copy Grice's list. In it is what everyone but you already knew: Hale ran |
| **Boss:** The Broker | Boss | Her crane takes a part off your ship and she writes the label. Hit the arm to get it back |
| **Character:** House Guest | Defend | Kane has moved into the spare room. So have his enemies |
| **Character:** The Wrong Holes | Haul | Bear asks you to move a hull and not to look at it |
| **Character:** Her Whole Squadron | Escort | **Wing.** Bring twelve pieces of the Seventh to one place |
| **Character:** Bigger Numbers | Tow | Wren fits Hale's new instruments. She tells you why, and makes you promise |
| **Character:** Class | Class | The first job with your companion |
| **Contract:** As Seen | Bare | Fly the lane in stock parts |
| **Contract:** Bulk Lot | Haul | Bring home a hold that is far too full |
| **Contract:** No Reserve | Waves | Wardens in every group |
| **Hidden:** Lot Zero | Crack | The oldest crate in the ring is a machine from the first batch. It has no friendly lights, and nowhere to fit them |

*Turn:* you ask him. Hale: `YES. I TURNED BACK.` He does not say anything else, and he has never
left a sentence there before.

### 3. The Count

*A volcanic lane that opens and shuts like a valve.* Everything runs on Otto Pym's clock, and Pym
has the only complete record of that night.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** On the Beat | Race | Run nine gates that open only between volleys |
| **Story:** Follow the Post | Tail | Stay behind the courier who carries Pym's log |
| **Story:** Dead Reckoning | Dark | Hale leads you through in the dark, by ear, and it is the best flying you have seen |
| **Story:** 21:14 | Crack | Open the clock tower. The log says the first ship was lost a minute before Hale turned |
| **Story:** Rush Hour | Escort | Get a town's convoy through at once. Someone on the gate waves you past and says well flown |
| **Boss:** The Gate | Boss | Pym's fortress: two halves that open on ten |
| **Character:** Kane Is Early | Chase | He has stolen your ship to show you how it is done |
| **Character:** Roll Call | Hold | **Wing.** Sit with Pym while he counts his squadron in. It takes all night and he lets you |
| **Character:** Half a Point | Decoy | Tanaka gives you a kill, and will not discuss it |
| **Character:** Both Sides | Haul | Dov's delivery is for the General. He asks you not to look |
| **Character:** Class | Class | The second job with your companion |
| **Contract:** Peak Hours | Waves | Fighters in every group |
| **Contract:** Loose Change | Catch | A ruptured toll barge, and three minutes |
| **Contract:** Weigh Station | Disarm | Shoot the guns off a toll house and leave the scales |
| **Hidden:** The Second Hand | Quiet | Match Pym's old patrol exactly. He is in the next ship, doing the same |

*Turn:* Pym's error is not an error. Hale did not break the line, because it was already broken. By
what?

### 4. Encore

*A blue resort world with a statue of a pilot on every beach.* Celeste Amari is the most loved
person in the Reach, and she does eight shows a week.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Plus One | Quiet | Arrive as guests. Tanaka sees the statue |
| **Story:** Stunt Double | Tail | Shadow Amari's fleet through a rehearsal and learn the show |
| **Story:** The Nose | Disarm | Tanaka wants the guns off the statue barge. Only the guns. Mostly |
| **Story:** Well Flown | Escort | General Thorne pins a medal on you. He asks Wren if the wings fitted |
| **Story:** Matinee | Defend | The show where Lieutenant Tanaka dies, with Lieutenant Tanaka in the audience |
| **Boss:** The Encore | Boss | Three rings of stage lights, and one warm gold lane with flowers in it |
| **Character:** Nine Hours | Hold | Tanaka tells you about the ice. She does not keep score |
| **Character:** The Tow Line | Tow | **Wing.** Bear and Tanaka fly it again, the way he found her |
| **Character:** Autographs | Decoy | Kane and Amari are in the same room. Get everyone else out |
| **Character:** Understudy | Race | Wren flies. She is good, and hates that you saw |
| **Character:** Class | Class | The third job with your companion |
| **Contract:** No Props | Waves | No power-ups |
| **Contract:** One Take | Crack | One mistake locks it |
| **Contract:** Room Service | Haul | Deliver without a scratch on it |
| **Hidden:** Standing Ovation | Waves | Amari's last show, with no audience. She asks you to be hard on her |

*Turn:* 88 names on the memorial, and one of them is on your left. If they got that wrong, what
else?

### 5. Lantern

*Ice, wrecks and one light still burning.* Where it happened. You are not allowed to be here, and
neither was anybody else.

This region runs in three parts. First come eight missions of preparation. Beating five of them, Day
4,390 included, opens the finale: Friendly Lights, The Log and the boss, flown in that order. The
four marked *after* open once you are home.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** No Entry | Dark | Cross an unlit field past sleeping machines while Finch reads you the regulations, then stops reading |
| **Story:** Seven of You | Decoy | Everyone who can fly pretends to be you. Kovar logs all seven |
| **Story:** Day 4,390 | Crack | Get into Lantern station. The light has a timer, and somebody has been winding it |
| **Story:** Friendly Lights | Quiet | Fly the night again, from the flight recorders. Every hole is from behind. The only mission in the region without a shot |
| **Story:** The Log | Tow | Tow the recorders out with Kovar behind you. Drop the line to dodge, then hook it again |
| **Boss:** The Dredge | Boss | Kovar's ice cutter, digging after you. She thinks you have robbed the graves, until she plays one |
| **Character:** Wrong Order | Escort | *After.* Fly Hale home. He tells you what he said, and which half he said first |
| **Character:** The Right Size | Defend | *After.* Bear has known for twelve years. He says why he kept quiet, and it is not a good enough reason, and he knows |
| **Character:** Flowers | Tail | *After.* Someone leaves flowers for the living. Follow the ship |
| **Character:** Relief Watch | Hold | **Wing.** Take Kovar's shift so she can sleep |
| **Character:** Class | Class | The fourth job with your companion |
| **Contract:** Cold Start | Race | Get out before the cold stops your engine |
| **Contract:** Fragile | Haul | The hold must not be hit |
| **Contract:** Searchlights | Waves | Lancers in every group |
| **Hidden:** Eighty-Eight | Defend | *After.* Tanaka crosses a name off, properly |

*Turn:* the machines killed them, Thorne launched them, and there is a tape. Finch: `THE BOARD HAS
NO RECORD OF A TAPE. THE BOARD IS LOOKING AT IT.`

### 6. The Long Odds

*A casino in a nebula that has never once closed.* The squadron comes apart, and Lucasta Hale is
taking bets on how long it lasts.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** House Rules | Bare | Finch will hand over the tape at Lucasta's table. To sit down you stake your ship |
| **Story:** The Turn | Defend | Hale goes alone to tell Lucasta. She has already called Thorne |
| **Story:** Empty Chair | Dark | Tanaka blames you, Wren blames Bear and Bear has stopped eating. Search for Hale |
| **Story:** Kane's Plan | Chase | Nobody likes it, it has his name on it, and it works |
| **Story:** Hers to Tell | Disarm | Take the guns off the courier with the tape and leave Finch at the controls |
| **Boss:** The House Edge | Boss | Lucasta will hear the tape if you win. She uses every class's special |
| **Character:** The Name on the Ship | Race | Lucasta kept his name. It was already painted on |
| **Character:** Table for Four | Hold | Make them sit in the same room until somebody talks |
| **Character:** Hedge | Decoy | Dov picks a side. It costs him the pads |
| **Character:** Thirty Years | Escort | **Wing.** Take Lucasta to where she last heard his voice, and play her the rest |
| **Character:** Class | Class | The last job with your companion |
| **Contract:** House Rake | Waves | Every wave raises the reward and what you lose |
| **Contract:** Under the Felt | Dark | The lane is hidden until you pay for a look |
| **Contract:** Marked Deck | Catch | One crate in five is a mine |
| **Hidden:** A Friendly Game | Race | Lucasta, no stakes. She does not cheat |

*Turn:* she hears all of it. Four seconds, then the rest, which the channel never carried. The tape
has one more voice on it, at 21:12, saying that the First is going home. Thorne has Hale, and Hale
is not resisting. `HE THINKS HE DESERVES IT. HE ALWAYS WAS AN IDIOT.`

### 7. Peace Day

*Everywhere you have been, all at once.* Thorne announces that no pilot will ever have to fly again.
He is grounding everybody, gently, with machines.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Grounded | Waves | Every ship in the Reach is told to land. You are in charge now, and say so. Nobody laughs |
| **Story:** Stand Down | Disarm | Pilots you know are flying for Thorne because they are tired. Stop them without hurting them |
| **Story:** Both Towns | Tow | Two towns and one water barge, and no lane open to either |
| **Story:** Somebody's Mother | Chase | The ship that leaves the parts. This time she lets you catch her |
| **Story:** Everybody Out | Escort | Get the Perch evacuated. Kane carries boxes. They are not his |
| **Boss:** The Quiet | Boss | Rosalind has orders to tow the Perch away, with a machine to see that she does |
| **Character:** The List | Haul | Wren does not say much to her mother. She hands her a wrench |
| **Character:** Visiting Hours | Quiet | Get a letter to Hale. It is mostly Tanaka's score |
| **Character:** The Second | Defend | **Wing.** Rosalind says what she saw, on an open channel |
| **Character:** Last Supper | Catch | Bear feeds everyone who has nowhere to land |
| **Character:** Not For Sale | Haul | Dov gives something away, and has to sit down |
| **Contract:** Panic Buying | Catch | Everything falls at once |
| **Contract:** Air Show | Chase | Run down the parade's flagship through its own fireworks |
| **Contract:** Minimum Crew | Waves | Start with one hull point and earn the rest back |
| **Hidden:** Night Desk | Tail | Someone at the Board is cancelling grounding orders one at a time |

*Turn:* the ceremony is at Lantern, on the anniversary. Every pilot in the Reach is invited, and the
machines still cannot tell who is who.

### 8. The First

*Lantern again, with all the lights on.* There used to be eight others.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Eight Others | Waves | Fight your way in. The aces join you one at a time, each in their own way, and Kane last, to be noticed |
| **Story:** Desk Job | Crack | Break Hale out. He has been offered a pension and has been considering it |
| **Story:** Wingman | Escort | Hale flies on your wing. He cannot see them. You tell him where, important word first |
| **Story:** Everyone Takes a Lane | Defend | Each friend you kept holds one lane |
| **Story:** Four Seconds | Hold | The machines launch. Finch opens the channel. What do you say first? |
| **Boss:** The Lantern | Boss | Thorne, with every machine there is, still congratulating you |
| **Character:** True Version | Decoy | Amari's last encore. She plays the villain, and is very good |
| **Character:** Even | Race | Tanaka ties with you, on purpose |
| **Character:** Kane's Lane | Tow | **Wing.** He gives it to the towns. His name comes off the sign, and he helps |
| **Character:** Still Painted On | Hold | Marcus and Lucasta finally have the conversation. Stay in range or the line drops |
| **Character:** Say It Again | Disarm | Finch reads the 88 names on air. Keep the channel up |
| **Contract:** Overtime | Waves | It does not stop until you do |
| **Contract:** Black Ice | Dark | Every machine in the field, and no lights |
| **Contract:** Last One Home | Race | The whole lane, one life |
| **Hidden:** Ninth | Waves | Fly Tryouts again, as the examiner |

### Class missions

| Region | Striker, with Tanaka | Vanguard, with Bear | Phantom, with Kane | Smuggler, with Dov |
| --- | --- | --- | --- | --- |
| 2 | One Shot | Standing In Front | How to Be Noticed | Nothing to Declare |
| 3 | Breathe Out | Door Policy | How to Leave | Two Sets of Books |
| 4 | Not the Nose | Somebody's Shield | How to Bow | A Rash |
| 5 | The One I Missed | Twelve Tows | How It Really Went | Somebody Else's Cargo |
| 6 | Your Shot | Let Me Take This One | How to Wait | On the House |

- **Tanaka** teaches a Striker to need only one shot, and learns to let someone else take it.
- **Bear** teaches a Vanguard to stand in front of people, and lets someone stand in front of him.
- **Kane** teaches a Phantom to be somewhere else, with style, and learns to hold formation.
- **Dov** teaches a Smuggler to sell to anyone, and learns what it costs.

## Mission kinds

Each kind is one set of rules in the mission data, so 135 missions come from 17 building blocks plus
their own scripts, foes and dialogue.

| Kind | Rule |
| --- | --- |
| Waves | Survive scripted groups, often under one special rule |
| Defend | Keep something behind you alive |
| Escort | Keep something moving beside you alive |
| Tow | Pull a load that slows you and swings. You can drop the line and hook it again |
| Haul | Your own ship is heavy, or its cargo must not be hit |
| Catch | Collect what falls and leave what should not be touched |
| Race | Beat a clock or a rival |
| Chase | Stop something that is running, without destroying it |
| Tail | Stay near something without being noticed |
| Quiet | Get through without firing, or with nothing to fire at |
| Dark | See only what is lit |
| Decoy | Draw fire away from someone |
| Hold | Stay inside a marked ring while something finishes |
| Disarm | Shoot the guns off and leave the ship |
| Crack | Break locks in the right order or at the right moment |
| Bare | Fly with less than your own ship |
| Boss | One per region, each with its own rules |

"Class" in the region tables is a mission of any kind from the class list above.

## Enemies

These are the war machines, built to win one night at Lantern and still being built. The eight in
the game keep their names, their behaviour and their rust red and oxide green, which is what a fleet
looks like when nobody is left to paint it. They were made without friendly lights.

**Four new ones,** each asking for a different answer:

| New enemy | From | What it does | Answer | Kept fair by |
| --- | --- | --- | --- | --- |
| Scavenger | Region 2 | Grabs a falling power-up and leaves with it | Shoot it before the edge and it drops everything | Never takes a part crate, and winds up before it grabs |
| Jammer | Region 3 | Drains your special while you are inside its ring | Leave the ring, or break it from any distance | A bright line to your ship while it drains |
| Shepherd | Region 4 | Makes one ally untouchable, and changes which every few seconds | Find the shepherd at the back | A gold line to that ally. It cannot protect another shepherd or a boss |
| Mender | Region 5 | One that becomes two, then four | Do not leave it for later | A countdown ring on the hull, weak hulls, and never more than four |

**Tuning** makes later regions harder without only adding hull points. Every ace has their machines
set up their own way, so from region 3 an enemy can carry one tuning, never two. Each has to be
readable at full speed from the enemy's outline, not from an icon.

| Tuning | Effect | How you see it |
| --- | --- | --- |
| Armoured nose | Piercing shots hurt it but stop there | A heavy front bumper |
| Dead man's switch | Bursts into shots if destroyed close to you | A dotted ring at that distance |
| Drag field | Slows you while you are near | A solid ring at that distance |
| Linked | Shares damage with its group | Lines between them |
| Swapper | Swaps places with an ally once, never next to you | A glowing arc for a second first |
| Second wind | Comes back once with a third of its hull | The wreck keeps glowing |
| Stripped down | Takes double damage and drops twice as much | Bright gold |

## Bosses

Every boss has a person at the controls, and you should be able to tell who from how it fights.
Villains talk only when a weapon breaks or a phase ends, while the guns are quiet.

| Region | Boss | Who | How it fights, and what gives them away | Rule that keeps it fair |
| --- | --- | --- | --- | --- |
| 1 | The Victory | Viktor Kane | The Dreadnought as it is built today, with a show-off spotlight before each big volley. When a part breaks he backs away to check the paint | The spotlight marks where the volley will land |
| 2 | The Broker | Philippa Grice | A crane lifts a part off your ship and three lights count down while she writes the label. Break the arm first | The part always comes back, win or lose. In stock parts it takes weapon levels instead |
| 3 | The Gate | Otto Pym | Ten bars light one by one with his shots. On ten the two halves open, every time | There is always a safe lane with a shot at the gap |
| 4 | The Encore | Celeste Amari | Three calm rings of stage lights, and one warm gold lane with flowers in it. Take the flowers without braking the ring and the curtain closes behind you | Shooting a brake stops a ring where you want it. The flowers are a real power-up if you do |
| 5 | The Dredge | Ilse Kovar | Her scanner looks for the recorders, not for you. When it finds them she comes straight down that column | Drop the line whenever you need to move. She stops to pick it up |
| 6 | The House Edge | Lucasta Hale | The rail beam, the dome, the blink and the cloak. A gold chip marks how close you dare to stay. Hold your nerve and she lowers her guard to salute | A large ship, a colour for each move, and never a beam straight out of the cloak |
| 7 | The Quiet | Rosalind Ellis | Two tugs drag the Perch up the screen. Hers pulls on a steady beat and never quite hits you. The machine's lunges at anything that drifts past. Break its line and she lets go of her own | The station stays out of the lane you dodge in |
| 8 | The Lantern | Edmund Thorne | Eight lamps on the hull, one for each squadron, and each fights like that ace. His patterns start as a parade and lose their order as the lamps go out. As each goes dark, the ace it belonged to calls in | Each lamp is dimmed by the answer you learned in that region |

## Classes, skills and loot

Names already in the game stay unless listed here. Numbers do not change in this step: the balance
pass comes after the enemies above exist.

| Class | In the squadron | Its special | Its skill branches |
| --- | --- | --- | --- |
| Striker | The shot. One pass, one hit | Rail Lance, from Tanaka's old ship | Rail Mastery is the shot, Gunnery is what you do until then, Afterburners is leaving |
| Vanguard | The one in front | Bulwark, off a rescue tug | Bulwark is cover, Fortress is patience, Broadside is the other approach |
| Phantom | The one they cannot find | Phase Drift, which Kane says he invented | Phase is in, Graze is nerve, Echoes is an alibi |
| Smuggler | The one who was never here | Cloak: a genuine machine transponder | Contraband, Tricks and Gunrunner, as already planned |

| Loot | In the story |
| --- | --- |
| Salvage | What the machines are made of, and what everything costs |
| Scrap, Standard, Tuned | Machine parts, by how well they came off |
| Prototype | Built for an ace and never delivered |
| Relic | A part from one of the ships lost at Lantern. Each has the name of who flew it |
| Fleet set | The Graveyard Fleet keeps its name: nine ships, one from each squadron |
| Carried artifacts | Things pilots kept in their cockpits. Somebody would like them back |

Relics planned in `RPG.md` keep their powers and names.

## How it is told

- **Radio in flight:** up to 44 characters a row and two rows at a time, which is what fits the
  screen at the game's small text size. A line plays for six seconds as a wave is announced, never
  during a boss's attack.
- **Briefings and debriefs at the Perch:** portraits, three to five short exchanges and at most one
  reply choice. Always skippable, and readable again from the map.
- **The Board notice:** one new line after each mission.
- **Painted panels:** one for each region's turning point, eight in all.
- **The mess at the Perch:** the background of the map screen. It is laid for nine squadrons and
  used by one. The tables fill as beaten aces turn up for dinner, and in region 6 it is empty.
- **The Board is one voice.** Every notice, rank and warning is read by the same person.

## Agreed with Javier

- Seeing everything takes about 60 hours, and reaching an ending about 45 (2026-12-21).
- The pilot is named by the player and answers with one of two short replies (2026-12-21).
- All classes share one story. Each has a companion with five missions of its own (2026-12-21).
- Ordinary enemies are mostly machines. **The main villains are human** (2026-12-21).
- The map is a star chart of linked missions. Free flight stays a separate roadmap item
  (2026-12-21).
- A squadron and its rival aces instead of the bar and its debt, funnier and closer to a space
  shooter, with a conventional team led by a seasoned pilot (2026-12-22).
- Portraits are realistic 3D renders of professionals in real flight gear. Hale has the gravity of
  someone who has seen too much, and Tanaka a face hardened by what it cost her (2026-12-22).
- Tryouts with this cast, played and approved (2026-12-22).

## Left open

- Whether voices get short synthesised sounds, decided together with sound and music.
- The Smuggler's frame has to exist before its five missions can be played.
