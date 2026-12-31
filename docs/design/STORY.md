# Story: The Ninth

This file is the story of record. It replaces *Collateral* (PRs 20 to 23), which Javier dropped
after playing it on 2026-12-22 for a squadron of pilots and the rival aces who hold the lanes.
**Built so far:** all fifteen missions of region 1 (Tryouts, Home Field, Special Delivery, Fill Her Up, Late for
Dinner, Crossfire, Roll Call, Both Wings, Keeping Count, The Ninth Seat, Bring It Back, Blackout, Straight Through, Hale's Hour and Victory Lap) with their briefings, debriefs and radio, the pilot's rank, the notices, and
the portraits of Hale, Tanaka, Bear, Wren, Dov, Finch and Kane. The dialogue is in `src/game/story.cpp`. The order
things are built in is under "Campaign" in [`docs/PLAN.md`](../PLAN.md). Rules for pilots, parts and
loot stay in [`RPG.md`](RPG.md); when a story step changes them, that file changes in the same PR.

## In short

You are the new pilot of the Ninth Squadron, the last one left of nine. Eight famous aces hold the
lanes of the Reach, and every one of them hates your commander, Marcus Hale. They have a reason.
Twelve years ago, on the last night of the war, Hale turned his squadron around and the other eight
did not come home. You take the lanes back one ace at a time, and find out what he tried to tell
them in the four seconds before his radio was cut.

**The question:** what is a win worth if you come home alone?

**The answer the story argues for:** nobody can promise to bring everyone back. You can promise to
go back for them.

**The tone:** a squadron comedy with something serious under it. The jokes come from people who know
each other too well, and from villains who mean every word. It stays funny to the end. Only the
finale of region 5 and one mission of region 6 go silent, on purpose.

## The world

**The Reach** is nine lanes at the edge of settled space. Everything the towns there eat, breathe
and burn comes down a lane, so whoever holds one holds the towns on it. The Ninth had the smallest.
Last month Viktor Kane took that too, and had signs made. That is why Hale is hiring.

**The Board** ranks every pilot alive. The top eight are the aces, and each has a lane, a flagship
and as many war machines as they care to run. They charge the towns for protection, mostly from each
other.

These facts explain things the player already does:

| In the game | In the story |
| --- | --- |
| You are shot down and try again | Ships break up and cockpits do not. Bear tows you home and keeps a bill, which grows |
| Any beaten mission can be replayed | The machines come off a production line. The lane needs flying again tomorrow |
| Ordinary enemies are machines, villains are people | The war was won by machines that fly themselves. The aces only tell them where |
| The machines do not shoot the aces | They leave each other alone, by a signal. Every flagship carries one of those transponders |
| Beaten aces come back | They eject too, and some of them have nowhere else to eat |
| Traders take salvage, not money | Dov will take anything he can weigh |
| Parts come from combat and from traders | Wren can rebuild anything you bring her. She cannot make it from nothing |
| Loot is better in later regions | The higher the ace, the better the machines |

### The Board notice

The result screen prints a notice after every mission: what you are wanted for, and what it adds to
your bounty.

- `SHOWING OFF WITHOUT A LICENCE. 310.`
- `EXCESSIVE SURVIVAL IN A CLOSED LANE. 310.`
- `FAILURE TO BE SHOT DOWN ON SCHEDULE. 400.`

It never blocks anything and never has to be paid. An ace files the claim and one person writes
every notice by hand: the Board's announcer, Ambrose Finch. Notices answer how you flew as well as
what you did, such as winning on your last hull point, taking no hits, or winning the same mission a
fifth time. That keeps the joke fresh over sixty hours. Later he starts fining himself.

- Region 6: `WITHHOLDING EVIDENCE. FINCH, AMBROSE. 800.`
- Region 8: `LEAVING A CHANNEL OPEN. FINCH, A. 99,999.`

The Board will not give Tanaka a bounty at all. It says she is a pilot using a dead woman's name,
and has written to her about it.

### Your rank

You start 912th. Every first win in Victory Lane moves you up, and beating Kane makes you ninth.
There it stops, for the rest of the game, and the Board does not say why. The seats above you were
never won by counting kills: each ace flew with the squadron of the same number. When you beat one,
that row on the Board reads `VACANT`, starting with Kane's.

## The secret history

What really happened, so that every mission can be written against it.

1. The war over the lanes lasted nine years. Nine squadrons fought it, about a hundred pilots, under
   **General Edmund Thorne**. By the end he had a fleet of machines that could finish it in a night.
   They fire on every ship that does not carry one of their own transponders.
2. Twelve years ago he sent all nine squadrons to **Lantern**, a station in the ice, to hold the
   enemy fleet in place, and led the First himself. He had transponders for all of them. He did not
   hand them out, because that would have told everyone what was coming, and somebody would have
   refused to go. At 21:12 he turned for home alone. At 21:13 the machines launched, into the middle
   of the battle, firing on both fleets. The war was over by morning.
3. The machines came out of the ice haze from behind, unlit, with every scope full of noise. To the
   other squadrons it looked as if the enemy had come through a gap in the line. **Marcus Hale** was
   on point for the Ninth and the only one close enough to see that they were ours. He thought they
   had gone wrong. He warned his own twelve first, on their own channel. At 21:14 he called
   everybody else.
4. The controller that night, **Ambrose Finch**, was ordered to cut the relay to the fleet. He did,
   after four seconds. What eight squadrons heard was `HALE TO ALL SQUADRONS. NINTH IS TURNING
   BACK.` His console went on recording: `THOSE ARE OUR MACHINES. GET OUT. EVERYBODY GET OUT.` It
   also has Thorne on it, two minutes earlier, on his private channel, going home.
5. **Viktor Kane**, eleven years on Hale's wing, had already broken formation to chase an enemy ace.
   He missed. He found the Eighth a pilot short, and stayed with them so as not to face Hale. Then
   his engine stalled, and the machines ignored a cold ship. That is how the great Viktor Kane
   survived Lantern: parked. He cut the time out of his own flight recorder, because it is
   later than everybody else's, and is loud so that nobody asks.
6. Eight squadrons stayed, 96 pilots. One left early. Seven came back, one from each of the others.
   Thorne told them that Hale had run and that the enemy came through the hole he left. It was the
   truth about somebody, only not about Hale. Then he gave each of them a lane and a seat on the
   Board. The official history says that the First was the last squadron to leave.
7. So there are 88 names on the memorial. One is **Kira Tanaka**, of the Fifth. Her leader saw her
   burn, reported her dead and flew home. **Tomas Okoro**, in a rescue tug nobody had sent, found
   her in the ice nine hours later.
8. Bear also saw that the holes in the wrecks were the wrong size. He reported it to Thorne, who
   told him it was an enemy prototype. He chose to believe that, because he wanted the war to stay
   over.
9. **Rosalind Ellis**, who led the Second, was right behind the First. She saw Thorne go and she saw
   the launch. Thorne did not threaten her. He asked after her daughter, by name. She took the seat,
   stopped speaking and never came home. Wren was fourteen. She knows exactly who the Second is, and
   does not discuss it.
10. The rest of the Ninth came home and left Hale one by one, because he could not prove what he saw
    and would not make excuses. Tanaka came to him six years ago, and Bear after her. They have heard what people
    say, and have never asked him, which he knows. He has never told Wren, or you. What he cannot
    forgive is the order he did it in: his own twelve first, and four seconds for everybody else.
    Under fire, he has said the important word first ever since.
11. Thorne has carried it too, and drew the other conclusion. If nobody flies, nobody is ever left
    out there. The machines are almost ready to run the lanes alone, and the aces have only been
    keeping the seats warm.

**Who knows what, at the start:** Thorne and Rosalind know everything. Finch knows what is on the
tape. Bear suspects and will not think about it. Hale knows the machines did it, believes they went
wrong, and takes Thorne for another survivor. He learns in region 5 that they were built that way,
and in region 6 that Thorne left. Tanaka knows only that somebody left her. The other six aces
believe Hale ran.

**Clues to plant early,** so the twists are fair but not obvious:

| Region | Clue | How it passes at the time |
| --- | --- | --- |
| 1 | In a fight, Hale puts the important word first | A commander's habit |
| 1 | Two perfectly matching wings turn up in a yard Wren had already searched, twice, with no dust on them. Their numbers are one apart, and there is a mark with two bars under the paint. Hale asks her to leave it at that | She is good at finding things |
| 1 | Tanaka asks who had the remote when the fifth ship flew, because an empty ship does not turn like that | Wren says it does not count as flying |
| 1 | You reach ninth and stop | The Board is petty |
| 1 | The Board lists an L. Hale in third. He says: `NO RELATION. ANY MORE.` | A joke, and it is also a joke |
| 1 | Finch: `I AM TO SAY THAT KANE IS WINNING. THERE. I HAVE SAID IT.` | He is bored with his job. In fact he cannot say that Kane is winning |
| 1 | The two sentries of Crossfire shoot at each other. The socket for their signal is empty, and Hale ends the talk about it | Old machines, badly kept |
| 1 | Every crate in Kane's depot is stamped First Squadron | Somebody forgot it after the war |
| 1 | The recorders of eight squadrons all stop within four minutes. They are the ones from the tail, with a name and a time on them. The ones with the voices were never found, and those of the eight are still at Lantern. Hale asks for the names without the times | He doesn't want to hear about the dead |
| 1 | Kane throws the recorders out, and the time is cut out of his own | He is vain, and careless with scrap |
| 1 | Kane's beacons look every ship up in a list from the end of the war, and only ever report one. Tanaka is crossed out in it | She says it can't count, and Hale that he did |
| 1 | The seat has the same two bars as the wings had, unpicked and with a nine sewn over them, and a note that is only about the left pedal. Wren says she knows what they are | She doesn't want to talk about it |
| 1 | Finch says that all eight aces report at midnight, that seven did, and that he is not to say who didn't | He is bored with his job |
| 1 | A woman in the town who flew for the other side asks Bear whose machines those were, at Lantern. Everybody on our side knows that they were hers. Bear changes the subject | An old soldier who doesn't want it to be her side's fault |
| 1 | The machines take a ship with its engine off for a wreck, and Hale says to remember that if yours ever stalls. It is how Kane lived through Lantern | How this mission is flown |
| 1 | The machines out there never stopped searching. Bear says that nobody told them the war is over | Old machines, badly kept |
| 1 | Hale calls every squadron in the same words, and says please only to the Third. The L. Hale on the Board led it | He is tired |
| 1 | One of the Fifth's recorders has Tanaka's name on it | A joke about the Board's list, until it isn't |
| 1 | Hale lets Tanaka read the instruments out loud | Old man, old ship |
| 2 | Bear says the holes in a wreck are the wrong size, and changes the subject | Bear is hungry |
| 2 | The oldest machine in the ring has its transponder bay welded shut from the factory | Shoddy work |
| 3 | Pym's log has the First gone at 21:13 and Hale turning at 21:14 | Pym calls it an error, and it bothers him |
| 3 | One ship turned at 21:12. Its name is cut out of the page | Pym is furious about the page |
| 4 | The machines in Amari's show carry Lantern serial numbers | War surplus |
| 4 | Thorne asks Wren whether the wings fitted | He seems to remember everybody |
| 4 | Pilots thank Thorne for letting them stop | He is kind to tired people |
| 5 | The light at Lantern has to be wound by hand, and it is wound | Kovar's job, surely. She says not |

## Cast

| Character | Who | Wants | Flaw | Secret | Where they end up |
| --- | --- | --- | --- | --- | --- |
| You | A pilot you name, the Ninth's rookie | To be good enough to stay | Says yes before asking what | None. You are the only one with no grudge from that night, which is why the others end up following you | Leads the Ninth. What that means depends on the ending |
| Commander Marcus Hale, 58 | Leads the Ninth | Everyone home | Carries it alone, and calls that duty | What he saw, and who he warned first. His eyes are going | On your wing, once. Then it depends on the ending |
| Kira Tanaka, 37 | Best shot in the Reach | To be counted | Turns everything into a score so she need not feel it | She is one of the 88 | Depends on the ending |
| Tomas "Bear" Okoro, 45 | Flies the heavy gunship and the tow line | Nobody written off, ever | Cheerful out of stubbornness, and laughs off what he should say | He reported the holes and took a comfortable answer | Says it out loud, in front of everyone |
| Wren Ellis, 26 | Flight engineer | Every ship back in one piece | Left fighter school because she could not walk past an empty chair | Who her mother is. Everyone knows, and nobody mentions it | Depends on the ending |
| Dov Marchetti, 55 | Trader, owner of the landing pads | Never to be owed anything by a hero again | Puts a price on everything, apologies included | He lost his own crews on lanes nobody guarded. He sells to Thorne, whose machines at least turn up | Gives something away, and has to sit down |
| Ambrose Finch, about 60 in our years | The voice of the Board, and a Lirri | To read out one true thing | Does as he is told, beautifully | He cut the relay, and kept the tape | Opens it |

### The aces

Eight human villains, one to a region. Each has a face, a voice, a flagship and an honest grudge
against Hale. **General Thorne is the main one.** Beating an ace never kills them, and what they do
next is half the story.

| Ace | Region and flagship | Wants | Underneath | What becomes of them |
| --- | --- | --- | --- | --- |
| Viktor "Victory" Kane, 48, the Eighth | 1, the Victory | To be admired, chiefly by Hale | He broke formation for a kill, missed it, and survived because his engine stalled | Turns up at the Perch for dinner and never quite leaves. Your worst wingman and, by region 8, not your worst friend |
| Philippa "Magpie" Grice, 62, the Seventh | 2, the Broker | One piece of every ship she beats | It began with the wingtips of her own squadron. While she has a piece of somebody, they are not all gone | Gives the pieces back, labelled. Labels everything in the mess, including Kane |
| Otto "Metronome" Pym, 57, the Sixth | 3, the Gate | Everything on time, and he will shout until it is | He counted his squadron out, and then counted for nine hours | His log is the first proof. He corrects the record, which hurts him more than losing. Times the soup |
| Celeste Amari, 44, the Fifth | 4, the Encore | To control the story, so that nobody checks it | On air she is warm and off air she is ice. Every night she tells how brave Lieutenant Tanaka died. She left her there | Meets Tanaka. Tells the true version live, and gives her the Fifth |
| Ilse Kovar, 53, the Fourth | 5, the Dredge | To have guarded something worth guarding | Twelve years keeping people off 88 graves, as ordered. Nobody told her what the order hid | Opens the field to the families. Breaks the ice for you in region 8 |
| Lucasta Hale, 55, the Third | 6, the House Edge | To prove that loyalty is a bet for fools | She was married to him. He turned back and she flew on, and she has never asked him why, because he might answer | Hears the tape. Does not forgive him. Has left a beacon lit for him for twelve years and will deny it |
| Rosalind Ellis, 54, the Second | 7, the Quiet | Her daughter left alone | She bought Wren's safety with silence, and has been leaving her parts ever since | Comes home, and is handed a wrench |
| **General Edmund Thorne, 67, the First** | 8, the Lantern | That nobody is ever left out there again | He is the one who turned back and left them. He gave Hale the blame because he could not carry it | Depends on the ending |

**Thorne agrees with this story, and that is what makes him dangerous.** He counts the ones who did
not come home, like Hale does. He goes to Lantern alone every year, winds the light and reads out
all 88 names. He knows their children's birthdays. He did the sum, a hundred pilots against another
nine years, and then could not stay to be part of it. Now he has a better sum, where nobody flies at
all. He is kind, he is grateful, and he retires people for their own good. Many of them are glad.

**He is in the story from the start:** a telegram of congratulations in region 1, a promotion you
did not ask for in region 2, a friendly voice on Pym's gate in region 3, the medal in region 4, the
order not to look in region 5, the man who has Hale in region 6, and the man on every screen in
region 7.

**Finch is not human.** He is a Lirri: seven feet of shaggy dark fur with gold eyes, and a Board sash
because no uniform fits. His people were in the Reach before anyone else and took no side in the war.
They hear everything, never forget a voice, and **cannot say a thing that is false**. They can leave
things out, and he has made an art of it. His own name takes four minutes to say and is mostly
growling, so he chose one from a human book, where he liked the idea of a finch.

That is why the Board hired him. When a Lirri reads the news, nobody checks it. What he passed on
from Lantern was true, every word, and it was half a sentence. He has read half sentences ever since,
and he knows exactly what they did. It is also why there is a tape: to a Lirri, wiping a voice is
killing somebody. The other Lirri you meet run relays, light buoys and post offices, and are the
people everyone asks to witness a bet.

The rule covers facts, not opinions. The charge on a notice is his opinion of your flying, and he has
plenty of those.

**Finch is not the villain.** He is the voice against you because he reads what he is given. From
the start he also slips you warnings, phrased as regulations.

### How each one talks

Each voice has a way of standing in the world and one habit that makes a line recognisable. The
habit is seasoning. A character whose every line is the habit is a catchphrase, not a person.

| Voice | Stance and habit | Samples |
| --- | --- | --- |
| Hale | Dry and calm. States the bad fact, then turns it. Under fire only: the important word first | `THE RADAR'S OUT. GOOD. NOW YOU'LL LOOK OUT OF THE WINDOW.` / `LEFT. I'LL EXPLAIN WHEN YOU'RE ALIVE.` / `DINNER'S AT SIX. COME HOME. IF YOU DON'T, I HAVE TO DO THE SPEECH AGAIN TOMORROW.` |
| Tanaka | Competes at everything. When you beat her, she invents a smaller category | `THAT'S FOURTEEN. YOU HAVE NINE AND A HALF. BEAR HELPED.` / `SECOND HELPING. CHEWING IS FOR THIRD PLACE.` |
| Bear | Will not let anyone be written off, and is usually cooking | `PORT ENGINE'S ON FIRE. GOOD. MY SANDWICH WAS ON THAT SIDE, GOING COLD.` / `STOP ARGUING. NOBODY DIES BEFORE SUPPER.` |
| Wren | Calls disasters by their part number. Frank about machines and hopeless about people | `THAT LIGHT MEANS NOTHING. PLEASE TELL ME IF IT BLINKS.` / `YOU CAN HAVE FOUR GUNS OR A TOILET. I ASKED TANAKA. YOU HAVE FOUR GUNS.` |
| Kane | Always on stage. His own publicity keeps backfiring | `YOU'RE FLYING UNDER KANE'S MOON. WIPE YOUR FEET.` / `I LET YOU WIN. IT TOOK EVERYTHING I HAD.` |
| Dov | Prices everything, to avoid being thanked | `FOUR HUNDRED. SIX IF YOU WANT A RECEIPT. SEVEN IF YOU WANT THE RIGHT NAME ON IT.` / `LAST HERO I TRUSTED OWES ME A TUG.` |
| Finch | Official notices, with help hidden in them. Never a lie, so listen for what he does not say | `THIS IS AN OFFICIAL WARNING. PLEASE DO NOT DUCK LEFT IN THREE SECONDS. THANK YOU.` / when he slips: `THIS IS A RECORDED MESSAGE. I AM RECORDING IT NOW. HELLO.` |
| Grice | Fond, and already choosing what to keep | `I'LL HAVE THE LEFT WING. IT NEVER SUITED YOU.` / `EJECT CLEANLY, DEAR. SCORCH MARKS ARE TERRIBLE FOR THE VALUE.` |
| Pym | An air traffic controller at the end of his rope | `GATE FOUR SHUTS IN SIX SECONDS. YOU ARE RUINING MY QUARTER-HOUR AVERAGE.` / `YOU ARE EARLY. GO BACK AND BE SHOT ON TIME.` |
| Amari | A live broadcast. Adores you on air. Off air, talks only to Dave, her sound man | `FOLKS, THIS BRAVE ROOKIE WILL NOW SHOW US THE EMERGENCY EJECT. APPLAUD!` / `CUT THEIR MIC, DAVE. THEY'RE IN MY LIGHT.` |
| Kovar | Reads you her log about you, as she writes it | `DAY 4,340. VISITOR. SHOT AT VISITOR. FEEL BETTER.` / `TRESPASSER, SECTOR FOUR. LOGGED AS DEBRIS. SAVES PAPERWORK.` |
| Lucasta | Quotes the odds and is charming about it | `FOUR TO ONE YOU SURVIVE THIS PASS. DON'T GET COCKY, I NEEDED TO MOVE THE LINE.` / `TELL MARCUS HE STILL FLIES LIKE HE'S PARKING.` |
| Rosalind | Hardly speaks, and only about your engine | `YOUR LEFT INTAKE IS RATTLING. HAVE IT SEEN TO.` / `WHO SHIMMED THAT THRUSTER? IT'S GOOD WORK. TELL THEM.` |
| Thorne | Congratulates you. Every threat is a promotion | `WELL FLOWN. I'M MOVING YOU TO A DESK.` / `MARCUS, YOU'VE DONE ENOUGH. I MEAN THAT AS AN ORDER.` / in region 8, when it breaks: `SIT DOWN. ALL OF YOU. I AM TRYING TO SAVE YOUR LIVES.` |

### Rules for the comedy

Sixty hours is a long time to stay funny, so the jokes have limits.

- One joke per exchange, and then somebody wants something.
- The jokes come from two people rubbing against each other, not one person doing their bit alone.
  The pairs: Tanaka and Kane, who both need to be best. Wren and Dov, over what things are worth.
  Bear and Hale, over what counts as resting. Wren and Bear, over what he keeps in the engine bay.
- A joke is never repeated. A running gag has to change each time it comes back.
- **The mess at the Perch is where the comedy lives.** From region 2 every briefing there has at
  least one beaten ace in it: Grice has labelled Kane's mug, Pym times the soup, Amari has views on
  the lighting. Hale allows no weapons at the table.
- People joke when things are bad, because these people do. Only the last three missions of region 5
  and Empty Chair in region 6 have no jokes at all.
- The villains are funny because they are sincere. Thorne is never the butt of a joke until region
  8.
- When a character drops their habit, something is wrong. That is the signal to the player.
- Your pilot answers with one of two short replies, one deadpan and one that makes trouble. Neither
  is ever the wrong one.

**Gags that change as they go:** Tanaka's categories. Bear's tow bill. Kane's name on things: on the
signs, then on bills, then on a target, then on something he gives away. The memorial statue of
Tanaka, who disagrees with its nose, and which keeps turning up in places it should not be. Hale's
speech, which you hear in Tryouts and give yourself in the last scene.

## The climax

It is the same for everyone. At 21:13 on the anniversary, at Lantern, Thorne will hand every lane to
the machines. All pilots are ordered to stay docked, for their own safety, and the freight will fly
itself. The Ninth goes to stop him, the aces you beat come too, and behind them come hundreds of
pilots nobody invited.

Thorne launches. He believes the sky is empty. When he is told it is not he does not believe it,
because he gave an order and he has forgotten what pilots are like. It is Lantern again, and he has
done it again.

Finch gets the relay open, and can hold it for four seconds. It is yours. The player picks what to
say:

- `MACHINES BEHIND YOU. ALL TURN NOW.`
- `NINTH IS GOING BACK FOR THEM. COME WITH US.`

Either way the whole field turns, and the choice changes who arrives first in the last battle and
what they say. This time the sentence gets finished.

## Endings

Thorne is beaten and alive. What is left is the machines, the truth and the Board. The three endings
are truth, safety and freedom, and each one costs the other two. All three are always available. The
seven missions marked **Wing** below, one for each beaten ace, make every ending better: each ace
you finished one for is there in the last scene, and does something about it.

- **Read it out.** Finch broadcasts the tape, and nobody has ever known a Lirri to lie. Hale's name is cleared, 88 families know, Thorne
  answers for it and so do the aces who took a seat. The machines are scrapped that night. *The
  price:* safety. There are not enough pilots. Two outer lanes go dark for years, and their towns
  ration air. The Ninth stays together and flies relief until it is thin with tiredness, and not
  everybody comes home every time.
- **Take the seat.** You become First, and the machines answer to you. The lanes are full and safe
  by evening, and no one will ever be left out there. *The price:* freedom, and your friends. Only
  machines may fly, and you are the one who enforces it. You keep what happened at 21:12 in a
  drawer, because the seat does not survive it. The last flight is the Ninth's last legal patrol.
  Hale shakes your hand and does not come back. Tanaka and Wren leave for the rim. The map screen
  moves to Thorne's office, which has a chair for visitors. He is your adviser, under house arrest,
  and the worst part is how often he is right.
- **Nine squadrons.** No Board, no seats and no machines. Everyone who can fly is needed at once,
  aces included, so there is an amnesty: no trials and no broadcast. The aces rebuild their
  squadrons and teach recruits what they should have been told. *The price:* the truth, and the
  crew. The families are told quietly, at their own doors, and **Hale's name is never cleared**. He
  says that is all right, and means it, and it is not all right. Tanaka takes the Fifth, Bear the
  rescue wing, and Wren goes to the Second. Thorne is left at Lantern, alone, to wind the light. The
  mess has one table laid. Then a rookie walks in, and the speech is yours: `THIS IS THE NINTH.
  THERE ARE EIGHT OTHERS.`

Each ending closes with one short flight of its own, on top of the 120. After any ending the map
stays open: beaten missions are flown again as memories, with the crew's lines changed to match, and
the missions marked *After the end* open.

## The eight regions

Each region has 15 missions: five story, one boss, five about characters, three contracts and one
hidden. The kinds in the second column are explained under "Mission kinds".

One of the five character missions in regions 2 to 6 belongs to the companion of your pilot's class,
marked **Class** below and listed under "Class missions". So a pilot's map has 120 missions, and the
game holds 135.

**What opens what.** The five story missions of a region open in order, so the plot cannot be
skipped or shuffled. The boss opens after all five and any three others. Until a region is complete,
its boss asks for the same share of the other missions there are. Missions marked *After* open when
the region's boss is beaten. Region 5 has its own order, explained there.

### 1. Victory Lane

*A cratered moon with one man's name on it.* You learn to fly, meet the squadron, and take your
first lane.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Tryouts | Waves | Everyone sets a test: Wren's painted targets, a place in Bear's shield, a count against Tanaka. Then Kane's raiders and their captain are not a test. You are in, and there is a price on you |
| **Story:** Home Field | Defend | Kane goes for the Perch while Wren has its guns in pieces on the floor. You hold them off alone, then cover her while she puts four guns back one by one, then lead three heavy ships in front of them |
| **Story:** Special Delivery | Catch | Dov's drivers throw our supplies on the move, with raiders after them. The red ones are from Kane, with his compliments: do not catch those, shoot them. The eggs come last, on the hauler |
| **Story:** Bring It Back | Tow | Kane fakes a distress call, because Bear goes to every one, and a mine kills his engine. You tow him home, for once. His shield still works, so he tells you to swing him at things. Then raiders cut at the line, and Kane hangs a chain of mines across the way that only Bear can open. Afterwards he says when it started: the night that nobody sent him, and there was somebody out in the ice all the same |
| **Story:** Blackout | Crack | Kane's guns run on a relay that was here before him, a machine from the war as wide as the lane. He bought it with the scrap and does not know what it does. You follow its cables to the fuses, shoot its core through the gaps in two rings, and break three locks at once. The maker's plate has been taken off, neatly. The moment it goes out, every machine in the lane starts to shoot at the others: it was sending them who is on their side. Hale has it written down, and tells Wren to send it to nobody |
| **Boss:** Victory Lap | Boss | Kane in the Victory. He has invited people, with grandstands, fireworks and show lights. Shoot the lights out, or he fights you with them |
| **Character:** Roll Call | Catch | Kane has bought a scow of scrap from the war and throws out the flight recorders of nine squadrons. Catch them, bundles before the strap gives, and shoot the mines he has hidden among them. The Ninth's own come last, with machines shooting at them, and then Kane's, with the time cut out of it. Bear puts them on the empty tables of the mess |
| **Character:** Keeping Count | Race | Kane's beacons read every ship in his lane and call it in. You put them out in three heats against Tanaka, who wants to know exactly how much better she is, and chase the messenger drones that carry the news themselves. Nothing shoots at her. The mast's log has only one ship in it all night |
| **Character:** Straight Through | Escort | Kane has closed the lane to a town of miners, and the way round takes nine days. Bear flies them food every week and will not go round. Three freighters without guns, which stop when you leave, because nobody flies alone out here. Raiders board them, and Kane's toll gates have curtains that only a ship gets through. Then one of them is damaged, and you stay behind with her until Bear turns back. A woman at the table in the town flew for the other side, and asks Bear whose machines those were, at Lantern |
| **Character:** Both Wings | Defend | Wren is outside on a line, welding the wings onto a fifth ship, and will not come in for a raid. The machines shoot at whoever is closer, so it had better be you. Then her parts rack is hit, and you fetch the right wing in pieces from under the noses of thieves. Then raiders go for her line. The ship flies for eleven seconds |
| **Character:** Hale's Hour | Quiet | He flies out alone every Thursday with the radio off, and the others don't ask. You follow him, without guns, through a field where machines from the war still search for engines and pass over anything cold. At 21:14 he stops, turns the radio on and calls the eight squadrons one after another, at the minute they were lost. Nobody answers. He knew you were there before the first wreck |
| **Contract:** Fill Her Up | Hold | Three fuel rings, thieves with hoses and one ring on tow |
| **Contract:** Crossfire | Waves | Kane has broken open a depot from the war and arms his raiders from it. You burn it down, using its own ammunition, so everything fires twice as fast. The two sentries that wake up have no signal, and shoot at each other as well as at you |
| **Contract:** Late for Dinner | Race | Take the short way past wrecks and Kane's walls, and be through the doors before they shut and Bear starts. Tanaka races you |
| **Hidden:** The Ninth Seat | Race | Somebody leaves parts for Wren in scrapyards at night. It is on the map once Roll Call, Both Wings and Keeping Count are beaten. You follow a ship without a name through a dark yard by your own lamp, neither too close nor too far, past machines that are only asleep. She leaves a crate, flickers her lights and goes. In it is a pilot's seat for the fifth ship, sewn by hand, with a nine where there were two bars. Nobody says who she is, and Wren asks not to be told |

*Turn:* a telegram from General Thorne: `WELL FLOWN.` The Board makes you ninth. Kane, being towed:
`ASK HIM ABOUT LANTERN.`

### 2. The Boneyard

*A ringed giant, and the ring is ships.* Everything lost in the war drifted here. Magpie Grice knows
whose it all was.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Finders | Quiet | Photograph three wrecks without waking what sleeps in them. On the way home you ask Hale. `YES. I TURNED BACK.` He does not say why, and you can hear that he is not saying it |
| **Story:** Stripped | Bare | Thorne promotes you to a desk. The transfer ship takes your parts with it. Win them back in flight |
| **Story:** Bigger Numbers | Tow | Bring home the bridge of a dead battleship, because its dials are huge. Then Wren tells you who they are for, and makes you promise |
| **Story:** Fair Swap | Catch | Kane stalls Grice with charm while you shoot open her scrap chute. Catch his tail fin and the Ninth's old cockpit recorder. Leave the mines |
| **Story:** Read the Wall | Hold | Copy the names on Grice's wall. She gives you her side of it, and she is not lying |
| **Boss:** The Broker | Boss | Her crane takes a part off your ship and she writes the label. Hit the arm to get it back |
| **Character:** House Guest | Defend | Kane has moved into the spare room. So have his enemies |
| **Character:** The Wrong Holes | Haul | Bear asks you to move some hull plates and not to look at them |
| **Character:** Her Whole Squadron | Escort | **Wing.** *After.* Guard Grice's tug while she brings twelve wingtips to one place |
| **Character:** The Label | Chase | A scavenger has made off with a wing. The name on it is from the Ninth, and he is alive and owes Bear money |
| **Character:** Class | Class | The first job with your companion |
| **Contract:** As Seen | Bare | Guns and engine only, and double salvage |
| **Contract:** Bulk Lot | Haul | Bring home a hold that is far too full |
| **Contract:** No Reserve | Waves | Wardens in every group |
| **Hidden:** Lot Zero | Crack | The oldest crate in the ring is a machine from the first batch. Its transponder bay is welded shut from the factory |

*Turn:* the question is no longer whether Hale turned back. It is why he will not defend himself.

### 3. The Count

*A volcanic lane that opens and shuts like a valve.* Everything runs on Otto Pym's clock, and Pym
has the only complete record of that night.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** On the Beat | Race | Run nine gates that open only between volleys, and be shouted at in all of them |
| **Story:** Follow the Post | Tail | Stay behind the courier who carries Pym's log |
| **Story:** Dead Reckoning | Dark | Hale leads you through in the dark, by ear, and it is the best flying you have seen |
| **Story:** 21:14 | Crack | Open the clock tower. The log has the First gone a minute before Hale turned, and a page with a name cut out |
| **Story:** Rush Hour | Escort | Get a town's convoy through at once. Someone on the gate waves you past and says well flown |
| **Boss:** The Gate | Boss | Pym's fortress: two halves that open on ten |
| **Character:** Kane Is Early | Chase | He steals your ship to beat Pym's clock, arrives four minutes early and blames the seat |
| **Character:** All Present | Hold | **Wing.** *After.* Pym counts his squadron in, out loud, and the machines will not let him finish. Hold the ring until he does |
| **Character:** Half a Point | Decoy | Tanaka's thrusters jam. Draw the fire while she shoots. She leaves you the last one, and will not discuss it |
| **Character:** Both Sides | Decoy | Keep Pym's customs drones off Dov's barge, until you see whose frigate it is meeting |
| **Character:** Class | Class | The second job with your companion |
| **Contract:** Peak Hours | Waves | Jammers, on a ten-second beat |
| **Contract:** Loose Change | Catch | A ruptured toll barge, and three minutes |
| **Contract:** Weigh Station | Disarm | Shoot the guns off a toll house and leave the scales |
| **Hidden:** The Second Hand | Tail | A small machine is going round Pym's old buoys, erasing one minute from each |

*Turn:* Hale did not break the line. The First was gone before he moved. The machines Pym logged as
`UNIDENTIFIED` came from behind.

### 4. Encore

*A blue resort world with a statue of a pilot on every beach.* Celeste Amari is the most loved
person in the Reach, and she does eight shows a week.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Plus One | Quiet | Arrive as guests. Tanaka sees the statue. It is of her, and it is about how she died |
| **Story:** Stunt Double | Tail | Shadow Amari's fleet through a rehearsal. Her stage machines carry Lantern serial numbers |
| **Story:** The Nose | Disarm | Tanaka wants the guns off the statue barge. Only the guns. Mostly |
| **Story:** Well Flown | Escort | See General Thorne's shuttle through an attack. He pins a medal on you, and asks Wren if the wings fitted. The other pilots in the queue are there to thank him |
| **Story:** Matinee | Defend | The show where Lieutenant Tanaka dies, with Lieutenant Tanaka in the audience. Then the stage machines lock on to the crowd |
| **Boss:** The Encore | Boss | Three rings of stage lights, and one warm gold lane with flowers in it |
| **Character:** Nine Hours | Hold | *After.* Tanaka's engine dies. Hold a ring round her until Bear can hook on, as he did the first time. She tells you about the ice, and does not keep score |
| **Character:** True Version | Decoy | **Wing.** *After.* Amari tells it live, and plays herself. Keep Thorne's machines off the transmitter |
| **Character:** Autographs | Decoy | Kane buzzes Amari's signing. Draw two fan clubs' security out over the water |
| **Character:** Understudy | Race | Wren flies a fighter. She is good, and hates that you saw |
| **Character:** Class | Class | The third job with your companion |
| **Contract:** No Props | Waves | No power-ups |
| **Contract:** One Take | Crack | One mistake locks it |
| **Contract:** Thin Ice | Tow | A leaking reactor. Drop it to let it cool, and do not lose it |
| **Hidden:** Backstage | Quiet | Photograph a hangar where machines are being repainted white, with doves |

*Turn:* 88 names on the memorial, and one of them is on your left. If they got that wrong, what
else? And why is a stage show flying machines from Lantern?

### 5. Lantern

*Ice, wrecks and one light still burning.* Where it happened. You are not allowed to be here, and
neither was anybody else.

This region runs in three parts. First come seven missions of preparation: No Entry, Seven of You
and Day 4,340 in that order, and the four without a mark. Beating the first three and any two others
opens the finale: Friendly Lights, The Log and the boss, flown in that order. The five marked
*after* open once you are home. Wrong Order and The Right Size have to be beaten before region 6
opens.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** No Entry | Dark | Cross an unlit field past sleeping machines while Finch reads you the regulations. They turn out to be directions |
| **Story:** Seven of You | Decoy | Everyone who can fly pretends to be you, Dov included, at his usual rate. Kovar logs all seven, with remarks |
| **Story:** Day 4,340 | Crack | Get into Lantern station. The light is wound by hand, and Kovar has never been let inside |
| **Story:** Friendly Lights | Quiet | Fly the night again, from the cockpit recorders, the ones with the voices. Every hole is from behind. The only mission in the region without a shot |
| **Story:** The Log | Tow | Tow the cockpit recorders out through the ice. Drop the line to dodge, then hook it again |
| **Boss:** The Dredge | Boss | Kovar's ice cutter, digging after you. She thinks you have robbed the graves, until she plays one |
| **Character:** Wrong Order | Escort | *After.* Fly Hale home. He tells you what he saw, and who he warned first |
| **Character:** The Right Size | Defend | *After.* Guard Bear's tug while he pulls the last plates from the ice. He tells you who he reported them to, and that he liked the answer |
| **Character:** Flowers | Tail | *After.* Follow an unmarked shuttle to the light. A man winds it, and reads out 88 names without a list. It is Thorne |
| **Character:** Relief Watch | Hold | **Wing.** *After.* Take Kovar's shift so she can sleep |
| **Character:** Class | Class | The fourth job with your companion |
| **Contract:** Cold Start | Race | Get out before the cold stops your engine |
| **Contract:** Fragile | Haul | The hold must not be hit |
| **Contract:** Searchlights | Dark | Lancers in every group, and no light but their beams |
| **Hidden:** Eighty-Eight | Defend | *After.* Tanaka crosses a name off, properly. Then she asks for a bounty |

*Turn:* the machines killed them, and they were built to. Thorne launched them, and there is a tape.
Finch: `THE BOARD HAS FILED NO RECORD OF A TAPE. THE BOARD IS LOOKING AT IT.`

### 6. The Long Odds

*A casino in a nebula that has never once closed.* The squadron comes apart, and Lucasta Hale is
taking bets on how long it lasts.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** House Rules | Bare | Finch sends the tape out through the casino, where nobody searches. Lucasta impounds it. To win it back you stake your ship |
| **Story:** The Turn | Defend | Hale flies in to tell her himself, on a beacon she says is broken. Thorne has followed him. Hold the way out until the Ninth is clear. Hale cuts his engines and gives himself up to buy you the time |
| **Story:** Empty Chair | Dark | Tanaka blames you, Wren blames Bear and Bear has stopped eating. Search for Hale, with nobody talking |
| **Story:** Kane's Plan | Chase | A distress call and a forty-metre hologram, both of himself, to lure out Thorne's dispatch yacht. The patrols shoot the hologram first. Nobody tells him why. You give the orders, because you are the only one nobody is angry with |
| **Story:** His to Tell | Disarm | Thorne is taking Finch and the tape home under escort. Shoot the guns off and leave Finch at the controls. He has a copy |
| **Boss:** The House Edge | Boss | Lucasta will hear the tape if you win. She uses every class's special |
| **Character:** The Name on the Ship | Disarm | Under the gold paint her ship still says HALE. Cutters are here to strip it for a debt. Take their torches off |
| **Character:** Table for Four | Hold | The crew are on four separate patrols, not speaking. Hold the one spot where the radio reaches everybody until somebody does |
| **Character:** Hedge | Decoy | Dov picks a side. It costs him the pads |
| **Character:** Thirty Years | Escort | **Wing.** *After.* Take Lucasta to where she last saw him. She finds his old transponder, and with it where he is being held |
| **Character:** Class | Class | The last job with your companion |
| **Contract:** House Rake | Waves | Every wave raises the reward and what you lose |
| **Contract:** Under the Felt | Dark | The lane is hidden until you pay for a look |
| **Contract:** Marked Deck | Catch | One crate in five is a mine |
| **Hidden:** A Friendly Game | Race | *After.* Lucasta, no stakes. She does not cheat |

*Turn:* she hears all of it. Four seconds, then the rest, then one more voice at 21:12, saying that
the First is going home. `MARCUS IS AN IDIOT. HE'S BEEN SORRY FOR SOMEBODY ELSE'S CRIME.`

### 7. Peace Day

*Everywhere you have been, all at once.* Thorne announces that no pilot will ever have to fly again.
The machines have been painted white. Everyone is to stay docked, and most of them are grateful.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Grounded | Waves | Every ship in the Reach is told to land. Tanaka points at Hale's chair until you sit in it |
| **Story:** Stand Down | Disarm | Pilots you know are flying for Thorne because they are tired and he has promised they can stop. Stop them without hurting them |
| **Story:** Both Towns | Tow | The freight flies itself now, to where the sum says. Two towns are not in the sum. Tow one water barge to both |
| **Story:** Somebody's Mother | Chase | The ship that leaves the parts, again. This time she lets you catch her, and Wren is on the radio |
| **Story:** Everybody Out | Escort | Get the Perch evacuated. Kane carries boxes. They are not his |
| **Boss:** The Quiet | Boss | Rosalind has orders to tow the Perch away, with a machine to see that she does |
| **Character:** The List | Haul | *After.* Bring Wren's tools out of the empty Perch. She does not say much to her mother. She hands her a wrench |
| **Character:** Visiting Hours | Quiet | Get a letter to Hale. It is mostly Tanaka's score |
| **Character:** The Second | Defend | **Wing.** *After.* Rosalind tells the other aces what she saw, on a closed channel. It takes her four tries to start |
| **Character:** Last Supper | Escort | Fly beside Bear's galley tug, round everyone who has nowhere to land |
| **Character:** Not For Sale | Haul | A crate of transponders through the blockade, so grounded pilots can fly. Dov invents a debt to explain it, and then signs for nothing and has to sit down |
| **Contract:** Panic Buying | Catch | Everything falls at once |
| **Contract:** Air Show | Chase | Run down the parade's flagship through its own fireworks |
| **Contract:** Minimum Crew | Waves | Start with one hull point and earn the rest back |
| **Hidden:** Night Desk | Tail | A small Board drone is going round the docks at night, undoing clamps |

*Turn:* the handover is at Lantern, on the anniversary, at 21:13. Hale is there. So is every machine
there is.

### 8. The First

*Lantern again, with all the lights on.* There used to be eight others.

The boss follows Four Seconds straight away. Even, True Colours and the three contracts can be flown
at any time, and three of them have to be, before Four Seconds. The missions marked *After the end*
open when the story is over.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Eight Others | Waves | Fight your way in. The aces join you one at a time, each in their own way, and Kane last, to be noticed |
| **Story:** Desk Job | Crack | Break Hale out. He will not leave until he has finished copying Thorne's patrol keys, on the back of the pension he was offered |
| **Story:** Wingman | Escort | Hale flies on your wing. He cannot see them. You tell him where, important word first |
| **Story:** Everyone Takes a Lane | Defend | Each ace you made a friend of holds one lane. Hold the rest |
| **Story:** Four Seconds | Hold | 21:13. The machines launch into a full sky. Finch opens the relay. What do you say? |
| **Boss:** The Lantern | Boss | Thorne, with every machine there is, still congratulating you |
| **Character:** Even | Race | Tanaka ties with you, on purpose, and has the form ready |
| **Character:** True Colours | Haul | Wren repaints the Ninth before the battle. Everyone wants a say, and Kane has brought stencils |
| **Character:** Kane's Lane | Tow | **Wing.** He tows his beacons out to the towns, free, for anyone to steer by. They still have his name on. It takes him all night |
| **Character:** Still Painted On | Quiet | *After the end.* Marcus and Lucasta have the conversation. Fly between them. Nobody shoots |
| **Character:** Say It Again | Disarm | *After the end.* Clear the jammers off the relay without hurting the dish. Finch reads 87 names, and stops. Tanaka is grinning |
| **Contract:** Overtime | Waves | It does not stop until you do |
| **Contract:** Black Ice | Dark | Every machine in the field, and no lights |
| **Contract:** Last One Home | Race | The whole lane, one life |
| **Hidden:** Ninth | Waves | *After the end.* Fly Tryouts again, as the examiner |

### Class missions

| Region | Striker, with Tanaka | Vanguard, with Bear | Phantom, with Kane | Smuggler, with Dov |
| --- | --- | --- | --- | --- |
| 2 | One Shot | Standing In Front | How to Be Noticed | Nothing to Declare |
| 3 | Breathe Out | Door Policy | How to Leave | Two Sets of Books |
| 4 | Spotlight | Somebody's Shield | How to Bow | A Tax Write-Off |
| 5 | The One I Missed | Twelve Tows | How It Really Went | Somebody Else's Cargo |
| 6 | Your Shot | Let Me Take This One | How to Wait | On the House |

- **Tanaka** teaches a Striker to need only one shot, and learns to let someone else take it.
- **Bear** teaches a Vanguard to stand in front of people, and lets someone stand in front of him.
- **Kane** teaches a Phantom to be somewhere else, with style. In region 5 he tells you, and nobody
  else, about the stalled engine.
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
looks like when nobody is left to paint it. They fire on anything without one of their own
transponders.

**Built** (`kVariants` in `src/game/combat.hpp`, `fit_out_wave` in `src/game/waves.cpp`,
`src/platform/enemies.cpp`)

**Variants.** From the second wave some machines come fitted out differently. A formation carries one
variant at most, on every machine of its kind, or every other one for drones with guns. About a third of the formations that can have one do at
threat 2, rising to 70% from threat 8. Threat is the wave of the endless run that a wave is as hard as.

| Variant | From threat | What it does | Answer | How you see it |
| --- | --- | --- | --- | --- |
| Drone, gunner | 2 | Fires aimed shots, but not at point blank | Shoot it first, it is still weak | Two barrels, orange |
| Drone, weaver | 3 | Swings wide and comes down faster | Lead it, or wait at the edge of its swing | Swept wings, green |
| Dart, returner | 3 | Turns round off the screen and dives again | Keep track of it, and aim behind you | Blue, with white side fins |
| Fighter, burst | 3 | Fires three quick shots in a row, each aimed at you | Keep moving | Three barrels, red |
| Fighter, flanker | 4 | Comes in from a side and holds level with you | Aim sideways, or move up and down | Long wings swept back, violet |
| Tank, siege | 4 | A ring of 12 shells between its fans | Stand further off, where the gaps are wide | Four mortars at its corners, brown |
| Splitter, cluster | 5 | Breaks into four darts, not two | Break it far away | Four pods, pink |
| Sower, seeker | 5 | Its mines drift towards you | Shoot them, or lead them away | A dish on its back, yellow |
| Warden, turret | 6 | Turns its shield to face you | Fly round it faster than it turns | A ring on its back, teal |
| Lancer, sweeper | 6 | Its beam burns for a second and follows you | Keep going the way you were going | A disc behind its barrel, orange |

**Elites.** Some formations are led by a machine that an ace keeps for show. It is a third larger, has two
and a half times the hit points and at least 18 more (18 times the wave's hit point scale), and has an extra
gun that fires fans of three. Its own guns fire a third more often, except a lancer's beam, so that a pair keeps
taking turns. A warden's shield is twice as strong, and a dart comes back three times. It is worth four times the score, a power-up more than one time in three and a part crate one
time in ten. Gold marks it: a halo, two arcs turning round it, and a gold frame with three chevrons on its life
bar. One comes with a wave from threat 2, two from threat 5 and three from threat 10. Bosses and what they launch are
never elites.

**Attacks from the sides and from behind.** Drones cross the field in a line from each side, darts dive
from the lower corners, and flankers come in level with the ship. The edge blinks for about a second where
any of them is about to come in, once for a line of drones. Nothing comes from below in Home Field and Both Wings, where the station is.

**Six that come only where a mission's script calls them** (Home Field, Special Delivery, Fill Her Up, Tryouts, Crossfire and Both Wings so far). They have no
variants and no elites.

| Machine | What it does | Answer | How you see it |
| --- | --- | --- | --- |
| Raider | Comes in low from a side, stops above the gun Wren is mending, beside her line, or below one of Dov's ships, and cuts at it with a torch | Turn round and shoot it, it is weak | A yellow wrecking tug with two claws and a blue torch |
| Breaker | Comes down to a third of the field, throws shells at the Perch and fans at you, and shrugs off two thirds of what you hit it with | It follows you, so lead it in front of the Perch's guns | A broad dark hull behind a red ram, and green arrows above each gun that works |
| Thief | Comes in from a side, hooks a hose to a fuel ring and makes off with a full tank, or with a part of the fifth ship's wing | Shoot it before it is gone and the fuel goes back, or the part falls free | A small purple pump under a tank twice too big for it |
| Raider captain | Leads the raiders at the end of Tryouts: fans, rings and a dive straight down a marked column, and twice calls for help | Lead the dive to one side, then shoot while the captain climbs back | A black and red ship with gold claws, and a name on the bar at the top |
| Riveter | A repair machine that stays round the ship and throws armour patches at it, which stop every shot and stick to the ship's nose | Shoot the riveter first, or shoot the patch to pieces. A bomb clears them all | A round orange machine with a rack of plates on one side and a blue torch on the other |
| Sentry | Two of them, with fans and rings for you, who break off to shoot at each other, and hit any machine in between | Get one behind the other and let them fight it out | A wide grey gunship with a turret, one with red lamps and one with blue, and a number over each |

**Life bars.** Every enemy but the mines has a small bar over it that goes from green to amber to red. A
warden's shield has a second one. Bosses and the raider captain have a bar at the top of the screen instead.

**Planned**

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
| Stripped down | Takes double damage and drops twice as much | Bare silver. Gold is for elites |

## Bosses

Every boss has a person at the controls, and you should be able to tell who from how it fights.
Villains talk only when a weapon breaks or a phase ends, while the guns are quiet.

| Region | Boss | Who | How it fights, and what gives them away | Rule that keeps it fair |
| --- | --- | --- | --- | --- |
| 1 | The Victory | Viktor Kane | A show-off spotlight before each big volley, a lap of honour once his guns are gone, and a dive straight at you. When a gun breaks he backs away to check the paint (built) | The spotlight marks where the volley will land. The lap and the dive are lit up first |
| 2 | The Broker | Philippa Grice | A crane lifts a part off your ship and three lights count down while she writes the label. Break the arm first | The part always comes back, win or lose. In stock parts it takes weapon levels instead |
| 3 | The Gate | Otto Pym | Ten bars light one by one with his shots. On ten the two halves open, every time | There is always a safe lane with a shot at the gap |
| 4 | The Encore | Celeste Amari | Three calm rings of stage lights, and one warm gold lane with flowers in it. Take the flowers without braking the ring and the curtain closes behind you | Shooting a brake stops a ring where you want it. The flowers are a real power-up if you do |
| 5 | The Dredge | Ilse Kovar | Her scanner looks for the recorders, not for you. When it finds them she comes straight down that column | Drop the line whenever you need to move. She stops to pick it up |
| 6 | The House Edge | Lucasta Hale | The rail beam, the dome, the blink and the cloak. A gold chip marks how close you dare to stay. Hold your nerve and she lowers her guard to salute | A large ship, a colour for each move, and never a beam straight out of the cloak |
| 7 | The Quiet | Rosalind Ellis | Two tugs drag the Perch up the screen. Hers pulls on a steady beat and never quite hits you. The machine's lunges at anything that drifts past. Break its line and she lets go of her own | The station stays out of the lane you dodge in |
| 8 | The Lantern | Edmund Thorne | Eight lamps on the hull. Seven fight like the seven aces, and as each goes dark the ace it belonged to calls in. The last is Thorne's own, and Hale calls in on that one. His patterns start as a parade and lose their order as the lamps go out | Each lamp is dimmed by the answer you learned in that region |

## Classes, skills and loot

Names already in the game stay unless listed here. Numbers do not change in this step: the balance
pass comes after the enemies above exist.

| Class | In the squadron | Its special | Its skill branches |
| --- | --- | --- | --- |
| Striker | The shot. One pass, one hit | Rail Lance, from Tanaka's old ship | Rail Mastery is the shot, Gunnery is what you do until then, Afterburners is leaving |
| Vanguard | The one in front | Bulwark, off a rescue tug | Bulwark is cover, Fortress is patience, Broadside is the other approach |
| Phantom | The one they cannot find | Phase Drift, which Kane says he invented | Phase is in, Graze is nerve, Echoes is an alibi |
| Smuggler | The one who was never here | Cloak: a genuine machine transponder, which overheats in seconds | Contraband, Tricks and Gunrunner, as already planned |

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
  used by one. The tables fill as beaten aces turn up for dinner, and after The Turn in region 6 it
  is empty.
- **The Board is one voice.** Every notice, rank and warning is read by the same person.

## Agreed with Javier

- Seeing everything takes about 60 hours, and reaching an ending about 45 (2026-12-21).
- The pilot is named by the player and answers with one of two short replies (2026-12-21).
- All classes share one story. Each has a companion with five missions of its own (2026-12-21).
- Ordinary enemies are mostly machines. **The main villains are human** (2026-12-21).
- **Ambrose Finch is an alien**, male, and not a humanoid one: big, furry and shaggy, without
  glasses (2026-12-22).
- The map is a star chart of linked missions. Free flight stays a separate roadmap item
  (2026-12-21).
- A squadron and its rival aces instead of the bar and its debt, funnier and closer to a space
  shooter, with a conventional team led by a seasoned pilot (2026-12-22).
- Portraits are realistic 3D renders of professionals in real flight gear. Hale has the gravity of
  someone who has seen too much, and Tanaka a face hardened by what it cost her (2026-12-22).
- Tryouts with this cast, played and approved (2026-12-22).

## Left open

- Whether voices get short synthesised sounds. For now the radio clicks as someone starts to speak.
- The Smuggler's frame has to exist before its five missions can be played.
