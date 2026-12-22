# Story: Collateral

This file is the story of record, chosen by Javier on 2026-12-21. **Built so far:** six region 1
missions as plain flights (The Reading of the Will, Opening Hours, The Tab, Two Drink Minimum,
Last Orders and First Reminder), on the star chart of their region, with their briefings, debriefs, radio
lines and Statement. Mags, Pell, Anselm, Dov, Crabbe and the Tally's hold screen have their portraits.
The dialogue is in `src/game/story.cpp`. Everything else is still to come. The order it gets built in is under "Campaign" in [`docs/PLAN.md`](../PLAN.md). Rules for
pilots, parts and loot stay in [`RPG.md`](RPG.md); when a story step changes them, that file
changes in the same PR.

## In short

You inherit a bar on a failing space station, its regulars, and a debt with its own battle
fleet. The lender is the Tally. It does not want you dead, because dead people do not pay. You
and the regulars decide to rob it, one vault at a time, until you open the biggest vault of all
and find that the Tally has been bankrupt for sixty years. One man already knew, and he has been
waiting to buy everything you love for nothing.

**The question:** what is a promise worth when the only thing holding everyone together is what
they owe?

**The answer the story argues for:** debt between people who know each other is just another word
for a community. The trouble starts when nobody is left at the other end of it.

**The tone:** a warm caper with a crew. The jokes come from people wanting things, never from
the setting winking at itself. Regions 5 and 6 go quiet on purpose.

## The world

**The Margin** is eight regions at the edge of settled space where everything was built on
credit: the stations, the ice, the air. Every coin in it is a Tally note, a promise that the
Tally will pay. **The Tally** repossesses what falls behind, up to and including towns.

These facts explain things the player already does:

| In the game | In the story |
| --- | --- |
| You are shot down and try again | The Tally tows debtors home and adds the towing to the bill |
| Any beaten mission can be replayed | The Tally restocks whatever you rob within the day. It is policy |
| Ordinary enemies are machines, villains are people | Collection craft fly themselves. The people in charge are Receivers and other local contractors, licensed by automatic writ for a cut. None of them has ever met anyone from Head Office, and they get the same hold music you do. Machines report straight to Head Office, not to them |
| Beaten villains come back | Nobody is killed. A beaten Receiver is towed home and billed, like you |
| Traders take salvage, not money | Dov says he is allergic to notes. He guessed the truth years ago, and even the Tally pays him in seized goods |
| Parts come from combat and from traders, never a station shop | Repossessed goods. You are repossessing them back |
| The trader's pad and HANGAR stop | Dov's landing pads, one favour each |
| Loot is better in later regions | The Tally keeps its best goods closest to home |

### The Statement

Your debt is a number on the map, and every mission adds a line to it on the result screen:

- `TOWING. 1 SHIP. 1 PILOT. 240.`
- `DAMAGE TO OUR PROPERTY WHILE STEALING IT. 900.`
- `AMBIENT AIR. 12.` and below it `AIR USED WHILE OBJECTING TO AIR CHARGE. 12.`

It never blocks anything and never has to be paid. The first sum, what Mags borrowed, is printed
separately and never changes. The Statement is the running joke, and it is also how the Adjuster
talks to you. One person writes every line by hand, and from region 5 they stop being about money.

- Region 5: `NO CHARGE TODAY. IT WAS WELL FLOWN.`
- Region 7: `ITEM. SIXTY YEARS BACK PAY. APPLIED TO HALFWAY AIR. BALANCE 0.`
- Region 7: `ITEM. I HAVE NOT SEEN THE SKY SINCE MARCH.`
- Region 8: `ITEM. I LEFT THE DOOR ON THE LATCH.`

## The secret history

What really happened, so that every mission can be written against it.

1. Sixty years ago the Tally failed. A junior liquidator, **Pell Ostrander**, was sent to close
   it. His meeting was at nine, with a clerk named **Constance Imber**.
2. On the way he worked out what closing it meant. Every note in the Margin would be worthless
   by noon, and four million people would own nothing. He stopped at a station called Halfway
   for one drink, to think. He has been on the same stool ever since, under four owners. Mags says
   he came with the lease.
3. Constance waited. Under the rules only a liquidator can end it, in one of two ways: dissolve the
   Tally, or assign it to somebody who can stand behind it. Until then collections continue. So she
   continued them, alone, for sixty years. She is the Adjuster, and every other department too.
4. Nine years ago the Tally called in the contracts of 41 dockworkers on Halfway. **Mags Oduya**
   borrowed to buy them out. She had no credit, so **Gus Tarrant**, who owned the bar, signed.
5. Two years ago Gus broke into the Reserve to steal the loan papers and found the vault empty.
   He could not tell anyone without ending the world, and could not go home without telling Mags.
   So he filed his own death certificate from the vault's terminal and stayed, living on supplies
   that drones still deliver for a staff that left long ago. He knew a debt passes to the heir. He
   had forgotten that he once made you his heir, on a napkin.
6. **Cornelius Stroud** once owed the Tally everything. He bought his Receiver's licence for Safe
   Harbour on credit, and eleven years ago worked out from Head Office's delays that nobody was
   there. He had no proof and told nobody. He decided never to owe again, and began turning notes
   into salvage through other people's hands. To be assigned the Tally he needs a liquidator, and
   Constance has refused his letters ever since, on the correct form.
7. In region 6 you stake a page of the Reserve's ledgers at Lucasta's table, and she sells you out
   to Stroud. The page is his proof, and it tells him who Pell is. Pell will not sign.
8. So Stroud publishes the page. The run on the bank is his crime, and partly your doing. It also
   counts as an emergency, and in an emergency a Receiver, First Class, may requisition the
   flagship. Constance's own rulebook has to hand him the Final Notice. He needs it to keep Pell
   from reaching her before nine and assigning or dissolving what Stroud thinks of as his.

**Clues to plant early,** so the twists are fair but not obvious:

| Region | Clue | How it passes at the time |
| --- | --- | --- |
| 1 | Pell's bottle has a wax seal and has never been opened | An old man's habit |
| 1 | Every form, from Towing to Appeals, carries the initials C.I. | A joke about paperwork |
| 1 | Mags will not open the urn the Tally sent. There is a fee for that | She is grieving |
| 1 | One crate on the barge you rob is addressed to C. Stroud, Safe Harbour, and is full of salvage | Rich people's shipping |
| 2 | A standing bid from Safe Harbour buys everything solid and no paper at all | A collector |
| 2 | Gus's ship is in an auction list, seized near the Reserve. His death certificate is in his own handwriting | The Tally is careless |
| 2 to 4 | Every department transfers you to the same voice | More bad service |
| 3 | The couriers carry stamped paper, not bullion | Pell says the real reserve stays on ice |
| 4 | A vault addresses Pell as an officer who is late for an appointment | He blames a clerical echo |
| 4 | Somebody has forced a hatch with a bar-tap wrench | Teddy calls it amateur work |
| 4 | The creditors at Stroud's grand dinner are all mannequins | A trap, or the rich being odd |
| 4 | Stroud, who owns a bank vault, will only be paid in salvage | He calls it an old habit |
| 5 | Among the ledgers are eleven years of polite letters from Stroud, all refused by C.I. | You have other things on your mind |
| 5 | Nobody has read Nine Percent's reports for years | It is hurt, and you comfort it |

The urn is knocked over in region 5. It is full of packing gravel.

## Cast

| Character | Who | Wants | Flaw | Secret | Where they end up |
| --- | --- | --- | --- | --- | --- |
| You | A pilot you name, heir to the bar | To keep one thing that is yours | Says yes too fast | None. You are the only one | Decides what a debt is |
| Mags Oduya, 51 | Barkeep and planner | The bar open and everybody in it | Plans for everything but people | The debt is hers | Lets somebody else hold the plan |
| Pell Ostrander, 87 | Bookkeeper, last stool on the left | To be left alone | Honest one day too late | He is the liquidator | Keeps a nine o'clock appointment |
| Nine Percent | Collection drone who defected | To understand gifts | Charges interest on kindness | Still reports your position, out of politeness | Gives something and does not write it down |
| Lucasta Hale, 44 | Rival captain of the House Edge | To retire undefeated | Cannot leave a table | Her crew of thirty is held against her debts | Folds a winning hand for you |
| Teddy Blanc, 38 | Safecracker | One perfect job | Vain | Her hands have shaken for a year | Ruins a beautiful lock to save people, then opens the last door by knocking |
| Anselm Boateng, 60 | The bar's doorman | To be forgiven | Apologises instead of explaining | He was the local bailiff who served the 41 | Serves one last paper, on Stroud, and does not apologise for it |
| Wick, 16 | Thief who returns things | To belong somewhere | Tests people by robbing them | She was listed as collateral at birth, for 11400 | Deletes her own entry |
| Dov Marchetti, 55 | Trader, owner of the pads | To be owed favours, never money | Sells to both sides | Knew the Tally was hollow and kept its fleet in spare parts anyway | Stops hedging |
| Gus Tarrant, 66 | Dead, for tax purposes | To come home | Runs from the conversation | He is alive in the vault | Washes glasses for a very long time |
| Constance Imber, 84 | The Adjuster | To be relieved at nine | Follows every rule | She is the entire Tally | Goes outside |

### The villains

The machines you shoot down belong to people, and those people are who you are really fighting.
Each region has a human villain with a face, a voice and a ship. **Cornelius Stroud is the main
one.**

| Villain | Region and ship | Wants | Underneath | What becomes of them |
| --- | --- | --- | --- | --- |
| Basil Crabbe, 49, Receiver, Second Class, of Halfway | 1, First Reminder | To be promoted | In debt himself: he borrowed to lease the licence, and your debt is what he needs to keep it | Loses it. From region 3 he is the bar's worst regular, and in region 7 he carries people's boxes |
| Philippa Grice, 62, auctioneer | 2, the Broker. Returns in 7 | A fair price for everything | Believes a price is the only honest proof that a thing matters. She admires what she sells, your ship included | Stroud will not pay her tow. The Broker goes up for sale, and Dov bids on it so that she can keep it |
| Otto Pym, 57, tollmaster | 3, the Gate. Returns in 7 | Exact change | He let someone through on credit once and was billed for it. The rule saves him from deciding who deserves mercy | When notes are worthless, ten means nothing. He opens the gate, and leaves it open |
| **Cornelius Stroud, 58, Receiver, First Class, of Safe Harbour** | 4, Safe Harbour. Gives the orders in 7. Flies the Final Notice in 8 | To be the one person everybody owes | Cannot bear to be in anybody's debt | Depends on the ending |
| Ilse Kovar, 53, contractor guarding the ice around the Reserve | 5, the Dredge | To have guarded something | Gave twenty years to what she thought paid for four million people's air. She was never cleared to open the door | Looks inside when the fight ends. In region 8 she cuts you a lane |
| Lucasta Hale, 44 | 6, the House Edge | Her crew back | Cannot take a gift. You free her crew first, so she fights you to settle what she owes | Learns to fold, and joins you |

**Stroud agrees with this story, and that is what makes him dangerous.** He too thinks a debt needs
a person at the other end. He wants it to be him. He pays your tow, your drinks and your station's
air before you can refuse, because a person who owes him is a person who stays. He remembers
everyone's name. For eleven years he has laid dinner for mannequins, rehearsing for the night when
the Margin has nowhere else to sit. Pell, Gus and Dov kept the secret because they were afraid of
what it would do. Stroud kept it because he saw his chance to be needed.

**He is in the story from the start:** a name on a crate and Crabbe's idol in region 1, the
standing bid in region 2, a friendly voice from a passing yacht in region 3, your host in region 4,
a bundle of letters in region 5, and the buyer at the table in region 6.

**Constance is not the villain.** She is the voice against you for eight regions because she keeps
her word, and the one who could release her broke his.

### How each one talks

Every voice has one rule, so a line is recognisable without a portrait.

| Voice | Rule | Samples |
| --- | --- | --- |
| Mags | Letters her plans. Never says she is worried | `PLAN A IS GOOD. LEARN PLAN C.` / `EAT SOMETHING. THAT IS PLAN B.` |
| Pell | Corrects you, then helps | `TECHNICALLY WE ARE NOT STEALING. TECHNICALLY.` / `IT IS LATER THAN I MEANT IT TO BE.` |
| Nine Percent | Exact numbers for feelings | `YOU SAVED ME. I OWE YOU 1.09 RESCUES.` / `MORALE IS DOWN 14 PERCENT SINCE HALFWAY. SHOULD I COMPOUND IT?` |
| Lucasta | Compliments you as she beats you | `LOVELY VAULT. I LEFT YOU THE DOOR.` / `THE ODDS SAY YOU DIE HERE. I BET AGAINST THEM. DO NOT COST ME MONEY.` |
| Teddy | Talks to the locks, not to you | `SEVEN PINS AND A BRASS SLEEVE. SOMEBODY WENT CHEAP ON YOUR SPRINGS.` / `IGNORE THE RATTLE. THAT IS JUST THE HULL.` |
| Anselm | Polite under fire | `PARDON ME. THAT PANEL WAS DENTED BEFORE YOU HIT MY SHIELD.` / `I USED TO KNOCK FIRST. IT DID NOT HELP.` |
| Wick | Lists what she took | `ONE DOCK PASS. ONE IGNITION KEY. HALF A MINT. YOU LEAVE YOUR LATCH OPEN.` / `I AM WORTH 11400. I CHECKED.` |
| Dov | Answers with a price | `FOUR HUNDRED. FIVE IF YOU ASK WHERE IT CAME FROM. THREE IF YOU DO NOT.` / `NO NOTES. THEY GIVE ME A RASH.` |
| Gus | Makes light of it to dodge the question | `I WAS GOING TO CALL. THEN I WAS DEAD. IT GOT AWAY FROM ME.` / `IT WAS THE ONLY PLACE THEY NEVER CHECK.` |
| Stroud | Always the host. Every threat is an offer | `STAY FOR DINNER. I ALREADY PAID YOUR TOW AND YOUR BAR TAB.` / `I AM NOT ANGRY. I HAVE SIMPLY BOUGHT YOUR AIR.` / `SOMEONE HAS TO OWN THE LIGHTS. YOU WOULD RATHER IT WAS A FACE YOU KNOW.` / in region 8, when the rule breaks: `STOP THE CLOCK. I PAID FOR THIS FLEET. DO NOT LEAVE MY TABLE.` |
| Crabbe | Bluster, with the worry showing | `RECEIVER SECOND CLASS CRABBE HERE. PLEASE AVOID THE PAINT. IT IS A RENTAL.` |
| Grice | Appraises everything, fondly | `SLIGHTLY USED PORT WING. STILL ATTACHED. DO I HEAR THREE HUNDRED?` |
| Pym | Counts | `THAT IS NINE. THE TOLL IS TEN. I CAN WAIT.` |
| Kovar | Logs everything, for nobody | `LOG SEVEN THOUSAND THREE HUNDRED. DOOR OPEN. SUSPECT IN SIGHT. ENGAGING.` |
| Constance | Forms and procedure, until they slip | `TRANSFERRING YOU TO COLLECTIONS. PLEASE HOLD. HELLO. THIS IS COLLECTIONS.` / `PLEASE HOLD. PLEASE. DO HOLD.` |

### Rules for the comedy

Sixty hours is a long time to stay funny, so the jokes have limits.

- One joke per exchange, and then somebody wants something.
- A joke is never repeated. A running gag has to change each time it comes back.
- Nobody jokes about being hurt, and nobody jokes in the last mission of regions 4 to 7.
- The villains are funny because they are sincere. Stroud is never the butt of a joke until region
  8.
- When a character stops using their rule, something is wrong. That is the signal to the player.
- Your pilot answers with one of two short replies. Neither is ever the wrong one.

## Endings

There is one climax, not two. Stroud's emergency writ runs out when Constance's shift does, so
getting Pell to her by nine is what beats him. At nine the Final Notice goes dark around Stroud in
the middle of a sentence. The bill for borrowing a flagship falls due at once, and it is every
piece of salvage he has. Anselm brings it to him.

Then Pell and Constance finally sit down, and you are the only other person in the room. A
liquidator can dissolve the Tally or assign it. Each ending gives something real and costs
something real.

- **Close the account.** Pell dissolves it. Every debt ends, and the money is gone for good. *The
  price:* the Margin shrinks. Stroud's salvage goes back to the towns and softens the blow, but the
  long-haul air tankers stop, Safe Harbour empties, and Halfway turns off half its lights to get
  through the lean years. Honest, free and hard. *Stroud* is left in a grand hotel with his
  mannequins and nobody who owes him anything. Always available.
- **Keep the books open.** Pell assigns it to you. You take Constance's chair and declare the notes
  good again, with Stroud's salvage behind them. People believe it because it is you, and everyone
  stays safe. *The price:* you. The map screen moves from the bar to her office, the crew visits
  when it can, and the last line of your last Statement is in your own handwriting. *Stroud* owes
  more than anyone, and he owes it to you. Always available.
- **Split the tab.** Pell assigns it to everybody, the way people do at the end of a night. Each
  town takes on a share of what the others owe, so nobody needs a lender. *The price:* the bar.
  Halfway's deed goes on the table as the shared guarantee, the one thing you wanted to keep. It is
  never a quiet neighbourhood place again: it is where the towns argue, for good. *Stroud* gets a
  stool at the bar and a share like anybody, and has to learn to owe people. It opens if you
  finished six of the eight missions marked **Town** below.

Each ending closes with one short flight of its own, on top of the 120. In all three Constance
sees the sky, and the reason differs. After any ending every mission stays open, with the crew's
lines changed to match.

One more thing is a joke with a lock on it. Pay back the first sum in salvage and the reply is
`THANK YOU. THERE IS A FEE FOR EARLY REPAYMENT.` and a hidden mission opens.

## The eight regions

Each region has 15 missions: five story, one boss, five about characters, three contracts and
one hidden. The kinds in the second column are explained under "Mission kinds".

One of the five character missions in regions 2 to 6 belongs to the companion of your pilot's
class, marked **Class** below and listed under "Class missions". So a pilot's map has 120
missions, and the game holds 135.

A region's boss opens after 10 of its other 14 missions. In two regions the ten must include what
the boss follows from: An Hour Ago and Thirty Names in region 6, and Sixty Years Late in region 8.
Region 5 has its own order, explained there.

### 1. Last Call

*A cratered moon, a half-empty station and the only light left on.* You learn to fly, meet the
regulars and find out what you have inherited.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** The Reading of the Will | Waves | Fly home with the deed while bailiffs try to serve you papers |
| **Story:** Opening Hours | Defend | Hold the bar while the regulars argue over whether to have a plan |
| **Story:** The Tab | Catch | Regulars pay what they owe Gus by throwing it out of moving ships |
| **Story:** Nine Percent | Tow | Bring in a damaged collection drone that keeps thanking you, itemised |
| **Story:** A Small Job | Crack | Rob one collection barge. It goes well, which worries Mags. One crate is addressed to C. Stroud |
| **Boss:** First Reminder | Boss | Basil Crabbe brings the Final Notice in person, as his idol Stroud would. The repairs go on your bill |
| **Character:** Gus Kept a List | Catch | **Town.** Finish the favours Gus promised people |
| **Character:** Plan C | Race | Mags times your escape route before she tells you what it is for |
| **Character:** The Usual | Escort | Fetch a bottle for Pell. It is sixty years old. He puts it with the other one |
| **Character:** Anselm Takes the Door | Defend | Anselm files objections that freeze half the raid. You deal with the half that will not queue |
| **Character:** Wick Was Here | Chase | Get your ship's keys back from someone much faster |
| **Contract:** Two Drink Minimum | Hold | Keep two supply rings open through a rush |
| **Contract:** Happy Hour | Waves | Everything fires twice as fast, you included |
| **Contract:** Last Orders | Race | Clear the lane before the clock |
| **Hidden:** The Left-Hand Stool | Quiet | Follow Pell to a radio buoy. He listens to nine o'clock strike, then goes home |

### 2. Pawn Row

*A ringed giant where everything ever repossessed is for sale.* The crew needs a safecracker,
and she is in hock.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Window Shopping | Quiet | Photograph three auction lots without being noticed |
| **Story:** Stripped | Bare | Your parts are seized. Start on stock and win them back in flight |
| **Story:** Teddy Blanc's Hands | Escort | Get Teddy out. She asks you to fly gently and will not say why |
| **Story:** Going Twice | Catch | Steal a lot from Philippa Grice's auction while the bidders shoot. Safe Harbour is outbidding everyone |
| **Story:** Lot Forty-One | Hold | Copy a list of 41 names. Mags goes quiet when she sees it |
| **Boss:** The Broker | Boss | Grice's crane barge lifts a part off your ship and opens the bidding. Hit the arm to get it back |
| **Character:** Dov Is Allergic | Haul | Move Dov's stock before the auditors count it. One customer always pays in salvage, and sends wine |
| **Character:** Exact Return | Chase | **Town.** Wick gives forty people back things they had forgotten losing |
| **Character:** Fair Market Value | Tow | Nine Percent tries to buy a present and asks what it should cost |
| **Character:** The Name on the Lot | Defend | Anselm finds his own signature on the 41 papers |
| **Character:** Class | Class | The first job with your companion |
| **Contract:** As Seen | Bare | Fly the lane in stock parts |
| **Contract:** Bulk Lot | Haul | Bring home a hold that is far too full |
| **Contract:** No Reserve | Waves | Wardens in every group |
| **Hidden:** Lot Zero | Crack | The first thing the Tally ever repossessed: a desk |

### 3. The Toll Road

*A volcanic lane where every gate wants exact change.* You learn how the Tally moves its money,
and that someone keeps getting there first.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Exact Change | Race | Run Otto Pym's nine gates, which open only between volleys |
| **Story:** Follow the Money | Tail | Stay behind a courier without being seen |
| **Story:** Heavy Paper | Tow | Steal its crates. They are full of stamped paper. Pell says the real reserve stays on ice |
| **Story:** Lovely Vault | Crack | Lucasta Hale got there first. She left the door |
| **Story:** Rush Hour | Escort | Take a convoy of toll dodgers through at once. A yacht pays its way past, and its owner wishes you luck |
| **Boss:** The Gate | Boss | Pym's own fortress: two halves that open only to fire |
| **Character:** A Gentleman's Wager | Race | Race Lucasta. She cheats, and tells you how |
| **Character:** The Regular Route | Decoy | **Town.** Mags visits one of the 41. Keep an audit sweep off her berth |
| **Character:** Politeness | Hold | Trace who keeps reporting your position. It is Nine Percent, and it is sorry |
| **Character:** Both Sides | Haul | Dov's delivery is for the Tally. He asks you not to look |
| **Character:** Class | Class | The second job with your companion |
| **Contract:** Peak Hours | Waves | Collection agents in every group |
| **Contract:** Loose Change | Catch | A ruptured toll barge, and three minutes |
| **Contract:** Weigh Station | Disarm | Shoot the guns off a toll house and leave the scales |
| **Hidden:** The Free Road | Dark | An unlit lane from before the Tally. Find and relight its three beacons |

### 4. Safe Harbour

*A blue resort world for people who are owed money.* The crew's best plan, and what is left of it.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** The Guest List | Quiet | Arrive as somebody else. Cornelius Stroud greets you by your real name, and shows you to a table |
| **Story:** Dress Rehearsal | Tail | Shadow a patrol yacht through its checkpoints and copy the timing |
| **Story:** The Real Thing | Crack | Mags's drawings are twenty years old. Teddy makes up the rest as you fly |
| **Story:** Clause Nineteen | Hold | Keep Pell in range of the vault while he reads it the rules. It knows his name |
| **Story:** Combination | Defend | Teddy works on the door by hand. Keep the patrols off her |
| **Boss:** Safe Harbour | Boss | Stroud turns the vault on you: three rings moving against each other. He loses gracefully and pays your tow |
| **Character:** Teddy Does Not Practise | Hold | Her hands. She tells you, and nobody else |
| **Character:** The Good Table | Escort | Anselm takes the crew to dinner in the wrong uniform. Stroud sends over a bottle, and an offer |
| **Character:** Thirty Chairs | Decoy | **Town.** Lucasta's crew is not allowed to leave her ship. Get their letters home |
| **Character:** What Wick Took | Chase | She stole her own file |
| **Character:** Class | Class | The third job with your companion |
| **Contract:** House Wine | Waves | No power-ups |
| **Contract:** Dead Bolt | Crack | One mistake locks it |
| **Contract:** Room Service | Haul | Deliver without a scratch on it |
| **Hidden:** The Creditors' Ball | Disarm | Take the guns off Stroud's gala yacht. Every guest at the table is a mannequin |

### 5. The Reserve

*Ice, silence and thirty metres of door.* The biggest vault in the Margin, and the end of the
first story you thought you were in.

This region runs in three parts. First come eight missions of preparation. Beating five of them,
Thirty Metres of Door included, opens the finale: The Folding Chair, Paperwork and the boss, flown
in that order. The four marked *after* open once you are home.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Courtesy Call | Dark | Cross an unlit trench past sleeping sentries while the Adjuster talks. She does not mention money |
| **Story:** Seven of You | Decoy | Every regular who can fly pretends to be you. Ilse Kovar, outside on the ice, logs all seven |
| **Story:** Thirty Metres of Door | Crack | The perfect job. Teddy's hands shake on the last lock, so you hold it steady together |
| **Story:** The Folding Chair | Quiet | The vault is empty except for Gus. The only mission in the region without a shot |
| **Story:** Paperwork | Tow | Escape with sixty years of ledgers in tow, and one man's letters. Drop the line to dodge, then hook it again |
| **Boss:** The Dredge | Boss | Kovar's ice cutter, digging after you. She thinks you emptied the vault, until she looks inside |
| **Character:** So a Dead Man | Escort | *After.* Take Gus home. He is funny the whole way, until the dock is in sight |
| **Character:** Whose Debt | Defend | *After.* Mags tells you. She has a plan for how to, and drops it |
| **Character:** One Drink | Hold | *After.* Pell tells you. It takes him most of the night |
| **Character:** Rounding Error | Tow | Nine Percent finds out that nobody has read its reports for years |
| **Character:** Class | Class | The fourth job with your companion |
| **Contract:** Cold Storage | Race | Get out before the cold stops your engine |
| **Contract:** Fragile | Haul | The hold must not be hit |
| **Contract:** Audit | Waves | Lancers in every group |
| **Hidden:** Two Years | Defend | *After.* How Gus spent them, flown from the inside of the door in a borrowed tug |

### 6. Hale's Table

*A casino in a nebula that has never once closed.* The crew comes apart. Pell has left, Mags
will not plan, Gus will not talk about it, and Lucasta is offered a deal.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** House Rules | Bare | Buy a seat with the only stake you have: one page of the ledgers |
| **Story:** All In | Race | Race Lucasta through a live battle |
| **Story:** An Hour Ago | Defend | Lucasta has sold you to Stroud, and calls to tell you the odds. He gets the page |
| **Story:** Thirty Names | Disarm | Free her crew without sinking the ship they are locked in |
| **Story:** Nobody's Plan | Chase | Wick steals one thing from everyone and leaves it all on the same table at Halfway |
| **Boss:** The House Edge | Boss | You have freed her crew, and Lucasta will not owe you for it. She uses every class's special |
| **Character:** The Forty-One | Defend | **Town.** They already knew. They have been paying Mags back in drinks |
| **Character:** The Paper I Served | Disarm | Anselm explains, for once, and does not apologise |
| **Character:** Hedge | Decoy | Dov picks a side. It costs him the pads |
| **Character:** The Stool Is Empty | Dark | Search the unlit lane to Head Office. Find Pell before Stroud's people do |
| **Character:** Class | Class | The last job with your companion |
| **Contract:** House Rake | Waves | Every wave raises the reward and what you lose |
| **Contract:** Under the Felt | Dark | The lane is hidden until you pay for a look |
| **Contract:** Marked Deck | Catch | One crate in five is a mine |
| **Hidden:** A Friendly Game | Race | Lucasta, no stakes. She does not cheat |

### 7. The Run

*Everywhere you have been, all at once.* Stroud has published the page. Every note in the Margin
is worthless, everyone finds out in the same hour, and he is the only one still buying.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** The Queue | Defend | Hold a line of frightened ships together while Pell, at last, tells people what to do |
| **Story:** No Refunds | Disarm | Panicked creditors seize whatever they can while Stroud buys it from them. These ships have people in them |
| **Story:** Good Neighbours | Tow | Two towns fight over a water barge. Tow it to both of them while they cut at your line |
| **Story:** The Price of Air | Crack | Halfway's air is behind a beautiful lock. Teddy breaks it with a hammer |
| **Story:** Moving Day | Escort | Get everyone off the station. Gus tries to stay behind, and Mags goes back for him. Crabbe carries boxes |
| **Boss:** Repossession | Boss | Grice and Pym are towing Halfway away for Stroud. Cut the lines |
| **Character:** 1.00 | Decoy | Nine Percent draws fire away from a stranger and does not send a bill |
| **Character:** Signed Off | Crack | Break into the registry barge so Wick can delete entry 11400 herself |
| **Character:** The Jar on the Bar | Catch | **Town.** Mags stops charging. People keep paying anyway |
| **Character:** Allergic to Goodbyes | Haul | **Town.** Dov gives away his stock |
| **Character:** Last Shift | Defend | **Town.** Anselm holds the door while the neighbours move out |
| **Contract:** Panic Buying | Catch | Everything falls at once |
| **Contract:** Bank Holiday | Chase | Run down a bullion ship through the clouds of worthless paper it throws at you |
| **Contract:** Overdraft | Waves | Start with one hull point and earn the rest back |
| **Hidden:** Night Deposit | Tail | Someone is paying strangers' debts. Constance is spending sixty years of unclaimed salary |

### 8. Head Office

*A lamp in one window of a building the size of a moon.* Everyone who owes you turns up.

| Mission | Kind | What happens |
| --- | --- | --- |
| **Story:** Favours Owed | Waves | Fight your way up the lane. Friends join you group by group. So does Pym, whose gate is open, and Kovar, cutting ice |
| **Story:** Please Hold | Race | She tries to keep you on the line. The maze is her switchboard |
| **Story:** Everyone Takes a Lane | Defend | Each friend you kept holds one lane |
| **Story:** The Night Shift | Quiet | One floor lit. One coat on the hook. Nobody else |
| **Story:** Sixty Years Late | Escort | Take Pell to his nine o'clock, with Stroud right behind you |
| **Boss:** Final Notice | Boss | Stroud has the helm until nine. Constance is on the radio, cancelling his writs one weapon at a time |
| **Character:** The Last Door | Crack | Teddy knocks |
| **Character:** Serving Papers | Tail | Anselm hands the 41 eviction papers back to Stroud, one by one, and does not apologise |
| **Character:** Fold | Decoy | Lucasta loses on purpose, in public |
| **Character:** What Are You Having | Hold | Gus and Mags finally have the conversation. Stay in range or the line drops |
| **Character:** Window Seat | Disarm | Shoot the frozen shutters off one lit window |
| **Contract:** Overtime | Waves | It does not stop until you do |
| **Contract:** Small Print | Dark | Every enemy has fine print |
| **Contract:** Closing Time | Race | The whole lane, one life |
| **Hidden:** Paid in Full | Waves | You paid. There is a fee |

### Class missions

| Region | Striker, with Teddy | Vanguard, with Anselm | Phantom, with Wick | Smuggler, with Dov |
| --- | --- | --- | --- | --- |
| 2 | Warm Hands | The Polite Way In | Finders | Nothing to Declare |
| 3 | A Lock With Opinions | Door Policy | Keepers | Two Sets of Books |
| 4 | Left-Handed | The Man Who Knocked | Item 11400 | A Rash |
| 5 | The One I Missed | Standing Between | Next of Kin | Somebody Else's Cargo |
| 6 | Let Me Watch You Do It | Not Sorry | Put It Back | On the House |

- **Teddy** teaches a Striker precision, and learns to let someone else hold the drill.
- **Anselm** teaches a Vanguard to stand in the way, and stops hiding behind doing his job.
- **Wick** teaches a Phantom to get in, and is caught by someone who does not send her away.
- **Dov** teaches a Smuggler to sell to anyone, and learns what it costs.

## Mission kinds

Each kind is one set of rules in the mission data, so 135 missions come from 17 building blocks
plus their own scripts, foes and dialogue.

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

These are the machines. The eight built enemies keep their behaviour and gain a job at the Tally.
The sprites stay: rust red and oxide green is what a fleet looks like after sixty years without a
repaint.

| Today | At the Tally | What it is there to do |
| --- | --- | --- |
| Drone | Bailiff | Turns up in numbers and will not leave |
| Dart | Process server | Must touch you for it to count |
| Fighter | Collection agent | Keeps its distance and keeps asking |
| Tank | Strongbox | Slow, armoured and worth opening |
| Splitter | Joint account | Close one and you are dealing with two |
| Sower and its mines | Clause layer | Leaves things for you to run into later |
| Warden | Guarantor | Stands in front of somebody else's debt |
| Lancer | Auditor | Finds you, draws a line, then acts on it |
| Dreadnought | The Final Notice | Drifts past half-rebuilt behind regions 3, 5 and 7, larger each time |

**Four new ones,** each asking for a different answer:

| New enemy | From | What it does | Answer | Kept fair by |
| --- | --- | --- | --- | --- |
| Repo tug | Region 2 | Grabs a falling power-up and leaves with it | Shoot it before the edge and it drops everything | Never takes a part crate, and winds up before it grabs |
| Meter | Region 3 | Drains your special while you are inside its ring | Leave the ring, or break it from any distance | A bright line to your ship while it drains |
| Notary | Region 4 | Makes one ally untouchable, and changes which every few seconds | Find the notary at the back | A gold line to that ally. It cannot protect another notary or a boss |
| Compound interest | Region 5 | One that becomes two, then four | Do not leave it for later | A countdown ring on the hull, weak hulls, and never more than four |

**Fine print** makes later regions harder without only adding hull points. From region 3 an enemy
can carry one clause, never two. Each clause has to be readable at full speed from the enemy's
outline, not from an icon.

| Clause | Effect | How you see it |
| --- | --- | --- |
| Non-transferable | Piercing shots hurt it but stop there | A heavy front bumper |
| Early termination | Bursts into shots if destroyed close to you | A dotted ring at that distance |
| Binding | Slows you while you are near | A solid ring at that distance |
| Joint and several | Shares damage with its group | Lines between them |
| Subject to change | Swaps places with an ally once, never next to you | A glowing arc for a second first |
| Automatic renewal | Comes back once with a third of its hull | The wreck keeps glowing |
| Unsecured | Takes double damage and drops twice as much | Bright gold |

## Bosses

Every boss has a person at the controls, and you should be able to tell who from how it fights.
Villains talk only when a weapon breaks or a phase ends, while the guns are quiet.

| Region | Boss | Who | How it fights, and what gives them away | Rule that keeps it fair |
| --- | --- | --- | --- | --- |
| 1 | First Reminder | Basil Crabbe | The Dreadnought as it is built today, with a show-off spotlight before each big volley. When a part breaks he backs away to check the paint | The spotlight marks where the volley will land |
| 2 | The Broker | Philippa Grice | A crane lifts a part off your ship and three gavel lights count down: going once, going twice, sold. Break the arm first | The part always comes back, win or lose. In stock parts it takes weapon levels instead |
| 3 | The Gate | Otto Pym | Ten bars light one by one with his shots. On ten the two halves open, every time | There is always a safe lane with a shot at the gap |
| 4 | Safe Harbour | Cornelius Stroud | Three calm rings, and one warm gold lane with a gift in it. Take the gift without braking the ring and the door closes behind you | Shooting a brake stops a ring where you want it. The gift is real if you do |
| 5 | The Dredge | Ilse Kovar | Her scanner looks for the ledgers, not for you. When it finds them she comes straight down that column | Drop the line whenever you need to move. She stops to pick it up |
| 6 | The House Edge | Lucasta Hale | The rail beam, the dome, the blink and the cloak. A gold chip marks how close you dare to stay. Hold your nerve and she lowers her guard to salute | A large ship, a colour for each move, and never a beam straight out of the cloak |
| 7 | Repossession | Grice and Pym | Two tugs drag Halfway up the screen. His pulls on a steady beat, and hers lunges at anything valuable that drifts past | The station stays out of the lane you dodge in |
| 8 | Final Notice | Cornelius Stroud | A lit clock on the prow runs from 8:55 to 9:00. His patterns start immaculate and lose their manners as it moves. At nine every gun dies mid-charge | Each weapon destroyed moves the clock on, so strong ships win sooner and tough ships outlast it |

## Classes, skills and loot

Names already in the game stay unless listed here. Numbers do not change in this step: the
balance pass comes after the enemies above exist.

| Class | In the crew | Its special | Its skill branches |
| --- | --- | --- | --- |
| Striker | The cracker. Opens things from a distance | Rail Lance: a drill for vault doors | Rail Mastery is doors, Gunnery is guards, Afterburners is leaving |
| Vanguard | The door. Stands where the trouble is | Bulwark: a blast screen from a bank lobby | Bulwark is cover, Fortress is patience, Broadside is the other approach |
| Phantom | The cat. In and out | Phase Drift: a courier's shortcut through walls | Phase is in, Graze is nerve, Echoes is an alibi |
| Smuggler | The inside job | Cloak: a genuine Tally transponder | Contraband, Tricks and Gunrunner, as already planned |

| Loot | In the story |
| --- | --- |
| Salvage | The only thing in the Margin that is worth what it says |
| Scrap, Standard, Tuned | Repossessed goods, by how well they were kept |
| Prototype | Seized from an inventor before it could be sold |
| Relic | An unclaimed deposit. Each has the name of who left it and why they never came back |
| Fleet set | The Defaulters: nine ships that refused to pay in the week the Tally failed. They were right. It replaces the Graveyard Fleet |
| Carried artifacts | Pledges. People pawned them, and somebody would like them back |

Relics planned in `RPG.md` keep their powers. Two change name to fit: Heart of the Dreadnought
becomes **Heart of the Final Notice**, and Supernova Seed becomes **Time at the Bar**.

## How it is told

- **Radio in flight:** up to 44 characters a row and two rows at a time, which is what fits the
  screen at the game's small text size. A line plays for six seconds as a wave is announced, never
  during a boss's attack.
- **Briefings and debriefs at the bar:** portraits, three to five short exchanges and at most one
  reply choice. Always skippable, and readable again from the map.
- **The Statement:** one new line after each mission.
- **Painted panels:** one for each region's turning point, eight in all.
- **The bar itself:** the background of the map screen. It fills with people, trophies and stools
  as you go, and in region 6 it is empty.
- **Every department is one voice.** Whichever office calls in regions 1 to 4, the same person
  answers after three seconds of hold music.

## Agreed with Javier

Settled on 2026-12-21:

- Seeing everything takes about 60 hours, and reaching an ending about 45.
- The pilot is named by the player and answers with one of two short replies.
- All classes share one story. Each has a companion with five missions of its own.
- Ordinary enemies are mostly machines. **The main villains are human.**
- Portraits are painted, like the ships (chosen on 2026-12-21 over a comic poster and a neon sign).
- The map is a star chart of linked missions. Free flight stays a separate roadmap item.
- A region's boss opens after 10 of its other 14 missions, except in region 5. The missions
  that must be among the ten in regions 6 and 8 were added later, after the villain review.

## Left open

- Whether voices get short synthesised sounds, decided together with sound and music.
- The Smuggler's frame has to exist before its five missions can be played.
