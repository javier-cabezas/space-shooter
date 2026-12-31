#include "game/story.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace shooter {

namespace {

using enum Speaker;

// ---------------------------------------------------------------- Tryouts

constexpr std::array kTryoutsBrief{
    Speech{Hale, "HALE. THIS IS THE NINTH SQUADRON. THERE USED TO BE EIGHT OTHERS. DO AS I SAY AND THERE'LL BE A NINTH TOMORROW."},
    Speech{Tanaka, "HE GIVES EVERY ROOKIE THAT SPEECH. THE LAST ONE CRIED."},
    Speech{Bear, "THAT WAS ME. IT'S A GOOD SPEECH."},
    Speech{Wren, "YOURS IS THE SHIP WITH TWO MATCHING WINGS. IT TOOK ME A MONTH TO FIND THEM. PLEASE BRING BOTH BACK."},
    Speech{Hale, "TEN WAVES OF RAIDERS ON OUR SUPPLY LANE. THIS IS YOUR TRYOUT. NOBODY TOLD THEM, SO THEY WON'T GO EASY."},
};
constexpr std::array kTryoutsReplies{
    Reply{"WHAT IF I LOSE A WING?", {Wren, "THEN REMEMBER EXACTLY WHERE YOU LEFT IT. I'LL GO OUT AND GET IT."}},
    Reply{"ANY ADVICE, COMMANDER?", {Hale, "DON'T BE BRAVE BEFORE WAVE FIVE. YOU'LL WANT SOME LEFT FOR AFTER."}},
};
constexpr std::array kTryoutsDebrief{
    Speech{Hale, "YOU BEAT TEN WAVES AND YOU CAME HOME. MOST ROOKIES PICK ONE. WELCOME TO THE NINTH."},
    Speech{Wren, "BOTH WINGS! AND THEY'RE THE SAME WINGS! NOBODY EVER BRINGS BACK THE SAME WINGS."},
    Speech{Kane, "VIKTOR KANE. EIGHTH BEST PILOT ALIVE. THOSE WERE MY RAIDERS, SO THERE'S A PRICE ON YOU NOW. IT'S SMALL. DON'T BE FLATTERED."},
    Speech{Tanaka, "SIX YEARS I'VE BEEN SHOOTING AT THAT MAN. WHERE'S MY PRICE?"},
    Speech{Hale, "HE FLEW ELEVEN YEARS ON MY WING. THEN ONE DAY HE WANTED THE KILL MORE THAN HE WANTED US HOME. WE'RE TAKING HIS LANE."},
};
constexpr std::array kTryoutsRadio{
    RadioCall{1, {Wren, "I PAINTED TARGETS ON SCRAP. SOME COME UP BEHIND YOU. THAT'S WAVE ONE, NOT A FAULT."}},
    RadioCall{2, {Wren, "YOUR ENGINE'S HOT. IT'S FINE. I'M FINE. DON'T LOOK AT THE GAUGE."}},
    RadioCall{3, {Bear, "SIT IN MY SHIELD, ROOKIE. IT CHARGES OFF YOUR ENGINE. I ONLY BROUGHT THE SANDWICHES."}},
    RadioCall{5, {Bear, "THREE OF THEM ARE SHOOTING AT ME. GOOD. THAT'S THREE NOT SHOOTING AT YOU."}},
    RadioCall{6, {Tanaka, "THE LEFT IS MINE, ROOKIE. SO IS THE RIGHT. YOU CAN HAVE WHAT I MISS."}},
    RadioCall{8, {Kane, "STILL TEACHING CHILDREN, MARCUS? THIS LANE IS MINE NOW. I HAD SIGNS MADE."}},
    RadioCall{9, {Hale, "THAT WAS KANE. HE TALKS WHEN HE'S WORRIED. KEEP HIM WORRIED."}},
    RadioCall{10, {Hale, "ROOM, ROOKIE. I'M COMING OUT. TANAKA, READ ME MY GAUGES."}},
};
constexpr std::array kTryoutsCues{
    CueLine{Cue::HalfTheTargets, {Wren, "YOU HIT THE ONE WITH THE FACE. I'D GIVEN IT A NAME. KEEP GOING."}},
    CueLine{Cue::ShieldDown, {Bear, "SHIELD'S OUT. COME BACK HERE, IT RUNS ON COMPANY."}},
    CueLine{Cue::TanakaCounts, {Tanaka, "TEN. I'M COUNTING OUT LOUD SO YOU CAN PICK IT UP."}},
    CueLine{Cue::CountWon, {Tanaka, "YOU OUTSHOT ME, AND I HAD MONEY ON YOU BEING HOME BY NOW. NOBODY TELLS BEAR."}},
    CueLine{Cue::CountLost, {Tanaka, "I WIN THE COUNT AND LOSE THE BET. I HAD YOU DOWN BY WAVE SIX. INCONSIDERATE."}},
    CueLine{Cue::Captain, {Bear, "THAT'S THEIR CAPTAIN. GOLD TRIM. KANE ONLY PAINTS THE ONES HE'D MISS."}},
};

// ---------------------------------------------------------------- Home Field

constexpr std::array kHomeFieldBrief{
    Speech{Wren, "BEFORE ANYONE SHOUTS, THE PERCH'S GUNS ARE ON THE FLOOR. ALL OF THEM. IN ORDER OF SIZE."},
    Speech{Hale, "KANE HAS NOTICED. HE'S SENDING THIRTEEN WAVES. WREN NEEDS TEN TO PUT THEM BACK. I'M CALLING THAT GOOD NEWS."},
    Speech{Bear, "THERE'S BREAD IN THE OVEN. IF THIS STATION SHAKES, IT SINKS, AND YOU'LL ALL EAT IT ANYWAY."},
    Speech{Hale, "STAY BETWEEN THEM AND THE PERCH. WHATEVER GETS PAST YOU HITS US."},
};
constexpr std::array kHomeFieldReplies{
    Reply{"WHY TAKE THEM APART?", {Wren, "THEY WERE WORKING. I WANTED TO KNOW WHY."}},
    Reply{"SHOULDN'T WE MOVE HOUSE?", {Hale, "WE COULD. THE ENGINES ARE ON THE FLOOR AS WELL."}},
};
constexpr std::array kHomeFieldDebrief{
    Speech{Wren, "EVERY GUN'S BACK ON. HALF OF THEM WERE ONLY HELD TOGETHER BY THE PAINT."},
    Speech{Bear, "THE BREAD SANK. I'M NOT BLAMING ANYONE. I'M JUST LOOKING AT WREN."},
    Speech{Wren, "ANYWAY. THAT'S AMBROSE FINCH ON THE RADIO. HIS REAL NAME TAKES FOUR MINUTES, AND MOST OF IT IS GROWLING."},
    Speech{Hale, "KANE ATE AT THAT TABLE FOR ELEVEN YEARS. HE KNOWS WHERE THE KITCHEN IS. NOT ONE OF THEM WENT FOR IT."},
    Speech{Tanaka, "SO HE CAN'T SHOOT AND HE'S SENTIMENTAL. I'M GOING TO ENJOY THIS."},
};
constexpr std::array kHomeFieldRadio{
    RadioCall{1, {Bear, "THE BREAD'S RISING. NOBODY SLAM ANYTHING."}},
    RadioCall{3, {Kane, "KNOCK KNOCK, MARCUS. DON'T GET UP. YOU WON'T BE NEEDING THE DOOR."}},
    RadioCall{5, {Wren, "I'M OUTSIDE WITH THE FIRST GUN. IF THEY GET TO ME, SHOUT. I'LL BE HUMMING."}},
    RadioCall{11, {Finch, "THIS IS THE BOARD. THREE HEAVY SHIPS ARE DUE. COMPLAINTS MUST BE IN WRITING."}},
    RadioCall{12, {Hale, "YOU CAN'T DENT THOSE. OUR GUNS CAN. IT FOLLOWS YOU, SO TAKE IT TO THEM."}},
};
constexpr std::array kHomeFieldGuns{
    Speech{Wren, "ONE GUN'S BACK ON! IT'S POINTING AT THE KITCHEN! NOBODY TOUCH ANYTHING!"},
    Speech{Wren, "THAT'S TWO! THE SECOND ONE HAS A SPOON IN IT. IT'S HOLDING. DON'T ASK FOR THE SPOON."},
    Speech{Wren, "THREE! I'VE FOUND OUT WHAT THE LITTLE SPRING WAS FOR!"},
    Speech{Wren, "FOUR! ALL FOUR! AND ONLY SIX BITS LEFT OVER!"},
};

// ---------------------------------------------------------------- Special Delivery

constexpr std::array kDeliveryBrief{
    Speech{Wren, "WE'RE OUT OF EVERYTHING. I MENDED THE HEATER WITH A FORK. IT WAS THE LAST FORK."},
    Speech{Dov, "KANE SHOOTS ANYONE WHO STOPS AT YOUR PAD. SO MY DRIVERS WON'T STOP. THEY'LL OPEN THE HATCH AND THROW."},
    Speech{Bear, "THERE ARE EGGS IN THAT ORDER, DOV."},
    Speech{Dov, "THEN KEEP THE RAIDERS OFF MY DRIVERS. THEY'RE NOT ARMED. THEY'RE BARELY DRIVERS. THE EGGS COME LAST, ON THE HAULER."},
    Speech{Hale, "KANE HAS SLIPPED ONE OF HIS OWN INTO EVERY LOAD, IN RED, WITH HIS COMPLIMENTS. DON'T CATCH THOSE."},
};
constexpr std::array kDeliveryReplies{
    Reply{"WHAT'S IN THE RED ONES?", {Tanaka, "A SIGNED PHOTOGRAPH OF HIM. THEN A BANG. THE BANG'S THE NICE PART."}},
    Reply{"SO YOU'RE HELPING US, DOV?", {Dov, "HELPING. WHO TOLD YOU THAT? THERE'LL BE A CHARGE FOR SAYING IT."}},
};
constexpr std::array kDeliveryDebrief{
    Speech{Wren, "HOSE! SPARK PLUGS! FORTY FORKS! I ONLY ASKED FOR ONE FORK!"},
    Speech{Dov, "FOUR HUNDRED FOR THE LOT. FORKS COME IN FORTIES. DON'T THANK ME, THAT'S ANOTHER FIFTY."},
    Speech{Bear, "ELEVEN EGGS OUT OF TWELVE. FROM A MOVING SHIP. ROOKIE, YOU'RE CARRYING MY SHOPPING FROM NOW ON."},
    Speech{Tanaka, "ONE RED ONE DIDN'T GO OFF. IT HAD HIS PHOTOGRAPH IN IT. IT'S ON THE FIRING RANGE. MY AIM'S NEVER BEEN BETTER."},
    Speech{Wren, "AND A FUEL PUMP WITH NO BILL ON IT. IT'S EVEN THE RIGHT ONE. DOV SWEARS IT ISN'T HIS."},
};
constexpr std::array kDeliveryRadio{
    RadioCall{1, {Dov, "FIRST DRIVER'S COMING IN. HE THROWS LIKE HE DRIVES, SO DUCK."}},
    RadioCall{2, {Hale, "THEY CUT AT THE DRIVERS FROM BELOW. YOU'RE BELOW THEM. USE THAT."}},
    RadioCall{4, {Kane, "DID MY PRESENTS ARRIVE? I WRAPPED THEM MYSELF. WELL, I WATCHED."}},
    RadioCall{5, {Tanaka, "SHOOT HIS PRESENTS WHEN HIS SHIPS ARE STANDING NEXT TO THEM. HE PAID THE POSTAGE."}},
    RadioCall{7, {Finch, "POSTAL NOTICE. THE RED PARCELS ARE LAWFUL POST. PLEASE BE OUT WHEN THEY CALL."}},
    RadioCall{9, {Bear, "THAT'S THE HAULER. THE EGGS ARE ON THE HAULER. NOBODY SNEEZE."}},
    RadioCall{11, {Dov, "THAT IS ITS TOP SPEED. I PAID EXTRA FOR THAT SPEED."}},
};
constexpr std::array kDeliveryMishap{
    Speech{Dov, "HE'S FINE. HE'S FLOATING HOME. HE CHARGES EXTRA FOR THAT, AND SO DO I."},
};

// ---------------------------------------------------------------- Fill Her Up

constexpr std::array kFillUpBrief{
    Speech{Dov, "THREE FUEL RINGS AND ONE ON TOW, AND RAIDERS WHO THINK FUEL'S FREE. NOTHING'S FREE. STAND IN EACH ONE UNTIL IT FILLS."},
    Speech{Hale, "STEP OUT AND IT DRAINS. SO THEY'LL ASK YOU TO STEP OUT. THEY'LL ASK VERY LOUDLY."},
    Speech{Tanaka, "SO THE JOB IS TO SIT THERE AND GET SHOT AT. BEAR, YOU'VE TRAINED YOUR WHOLE LIFE FOR THIS."},
    Speech{Bear, "IT'S NOT SITTING THERE. IT'S BEING RELIABLE."},
};
constexpr std::array kFillUpReplies{
    Reply{"WHAT DOES IT PAY?", {Dov, "A FAIR PRICE. I WORKED IT OUT MYSELF, TO SAVE YOU THE TROUBLE."}},
    Reply{"WHY NOT DO IT YOURSELF?", {Dov, "BECAUSE I KNOW WHAT A SHIP COSTS."}},
};
constexpr std::array kFillUpDebrief{
    Speech{Dov, "ALL FULL. YOU'VE EARNED ONE TANK, LESS THE AIR YOU BREATHED ON MY PAD."},
    Speech{Wren, "YOUR PUMP READS FOURTEEN PERCENT HIGH, DOV. I TOOK IT APART WHILE YOU WERE TALKING."},
    Speech{Dov, "NOBODY'S EVER COME BACK TO COMPLAIN."},
    Speech{Wren, "THEY COULDN'T. THEY'D RUN OUT OF FUEL."},
    Speech{Hale, "TWO TANKS, DOV, AND SHE'LL PUT IT BACK TOGETHER. THREE, AND SHE WON'T TOUCH IT AGAIN."},
};
constexpr std::array kFillUpRadio{
    RadioCall{1, {Wren, "DON'T FIRE NEAR THE FUEL. NO, YOU'LL HAVE TO. FIRE POLITELY."}},
    RadioCall{3, {Dov, "EVERY SECOND YOU'RE OUT OF THAT RING, I CAN HEAR MONEY LEAVING."}},
    RadioCall{5, {Dov, "IS THAT A HOSE? THAT'S A HOSE! THEY HAVEN'T EVEN ASKED THE PRICE!"}},
    RadioCall{6, {Hale, "SHOOT A THIEF AND THE FUEL COMES BACK. LET IT GO AND YOU FILL THAT RING TWICE."}},
    RadioCall{7, {Finch, "REGULATION FOURTEEN. LOITERING IN A FUEL RING IS FORBIDDEN. PLEASE LOITER FASTER."}},
    RadioCall{9, {Bear, "THE LAST ONE'S ON THE MOVE. IT'S LIKE SITTING STILL, BUT WITH STEERING."}},
    RadioCall{10, {Tanaka, "YOU'RE BEING TOWED IN CIRCLES BY A GROCER. I'M NOT SAYING ANYTHING."}},
};
constexpr std::array kFillUpMishap{
    Speech{Dov, "THAT ONE GOT AWAY WITH MY FUEL! SOMEBODY'S PAYING FOR IT. I'LL TELL YOU WHO."},
};

// ---------------------------------------------------------------- Late for Dinner

constexpr std::array kDinnerBrief{
    Speech{Bear, "THE STEW'S AT SIX. IT'S MY MOTHER'S RECIPE. SHE WOULD HAVE WAITED FOR YOU. I WON'T."},
    Speech{Hale, "WE'RE ON THE WRONG SIDE OF THE LANE, AND ITS DOORS SHUT AT SIX AS WELL. EVERY GATE YOU FLY THROUGH BUYS YOU A MOMENT."},
    Speech{Tanaka, "LAST ONE IN WASHES UP. I COULDN'T TELL YOU WHERE THE SINK IS."},
};
constexpr std::array kDinnerReplies{
    Reply{"CAN'T BEAR KEEP IT WARM?", {Bear, "HE CAN HEAR YOU. AND NO."}},
    Reply{"WHAT'S IN THE STEW?", {Wren, "ONIONS. AFTER THAT IT DEPENDS WHAT HE WAS STANDING NEAR."}},
};
constexpr std::array kDinnerDebrief{
    Speech{Bear, "FIVE FIFTY-NINE. WIPE YOUR FEET. SIT DOWN."},
    Speech{Tanaka, "MY WATCH SAYS ONE THING AND THE GATE SAYS ANOTHER. I'VE BROUGHT THE WATCH TO THE TABLE."},
    Speech{Hale, "NOBODY STARTS UNTIL EVERYBODY'S IN. IT'S THE ONE RULE HERE I NEVER HAD TO EXPLAIN."},
    Speech{Wren, "BEAR, THERE'S A BOLT IN MINE."},
    Speech{Bear, "THAT'S WHERE IT WENT. WHOEVER FINDS IT WASHES UP."},
};
constexpr std::array kDinnerRadio{
    RadioCall{1, {Bear, "THE ONIONS ARE IN. THE CLOCK'S RUNNING. SO ARE MY EYES."}},
    RadioCall{3, {Tanaka, "THE TRICK IS TO GO FASTER TOWARDS THE THINGS YOU'D HIT. THAT'S THE WHOLE TRICK."}},
    RadioCall{5, {Kane, "THE LANE IS CLOSED FOR MY PORTRAIT. ALL FORTY OF THEM. DO GO ROUND."}},
    RadioCall{9, {Finch, "TRAFFIC NOTICE. THE DOORS ARE DUE TO CLOSE. THEY ALWAYS STICK A LITTLE. THANK YOU."}},
};

// ---------------------------------------------------------------- Crossfire

constexpr std::array kCrossfireBrief{
    Speech{Dov, "KANE'S RAIDERS ARE FIRING TWICE AS MUCH AS LAST WEEK, AND NOBODY'S BUYING AMMUNITION. I'D KNOW. I SELL IT."},
    Speech{Hale, "HE'S BROKEN OPEN A DEPOT FROM THE WAR. IT'S BEEN SHUT FOR TWELVE YEARS. IT SHOULD HAVE STAYED SHUT."},
    Speech{Wren, "BEAR GOT US ONE CRATE OF IT. YOUR GUNS WILL FIRE TWICE AS FAST. SO WILL EVERYTHING ELSE OUT THERE."},
    Speech{Hale, "USE THAT CRATE AND BURN THE REST. IF ANYTHING IN THERE WAKES UP, DON'T CALL IT ON THE RADIO. IT WON'T BE LISTENING."},
};
constexpr std::array kCrossfireReplies{
    Reply{"WHAT WOULD WAKE UP?", {Hale, "WHATEVER THEY LEFT TO GUARD IT. NOBODY WENT BACK TO TELL IT THE WAR WAS OVER."}},
    Reply{"CAN WE KEEP SOME OF IT?", {Wren, "NO. IT'S MADE FOR MACHINES. THEY DON'T MIND WHEN A BARREL MELTS. I DO."}},
};
constexpr std::array kCrossfireDebrief{
    Speech{Dov, "THAT WAS THE BIGGEST PILE OF STOCK I EVER SAW, AND I WATCHED IT BURN. NOBODY TALK TO ME."},
    Speech{Wren, "THOSE TWO GUNSHIPS WERE ON THE SAME SIDE. SAME YARD, SAME YEAR. THERE'S AN EMPTY SOCKET WHERE THE SIGNAL GOES."},
    Speech{Bear, "NO SIGNAL, AND THEY TAKE YOU FOR THE ENEMY. WHOEVER YOU ARE. EAT YOUR SOUP, WREN."},
    Speech{Wren, "BUT WHO SENDS A MACHINE OUT WITHOUT ONE?"},
    Speech{Hale, "THAT'S ENOUGH FOR TONIGHT. GOOD FLYING, ROOKIE."},
};
constexpr std::array kCrossfireRadio{
    RadioCall{1, {Kane, "THAT'S MY DEPOT, MARCUS! I FOUND IT! WELL, I FOUND THE DOOR!"}},
    RadioCall{3, {Dov, "EVERY CRATE'S STAMPED FIRST SQUADRON. WHO WALKS AWAY FROM THIS MUCH STOCK?"}},
    RadioCall{6, {Wren, "REPAIR MACHINES! THEY THROW ARMOUR ON ANY SHIP THEY SEE. YOU'RE A SHIP. SHOOT IT OFF."}},
    RadioCall{8, {Finch, "THE BOARD HAS NO RECORD OF THIS DEPOT. I WAS ASKED TO SAY SO. I WAS NOT ASKED WHY."}},
    RadioCall{10, {Hale, "ENGINES. TWO BIG ONES, WARMING UP BEHIND THIS LOT. KEEP YOUR GUNS CHARGED."}},
};
constexpr std::array kCrossfireCues{
    CueLine{Cue::Overdriven, {Wren, "THEY'RE CHARGED! HOLD THE TRIGGER DOWN! I'LL WORRY ABOUT THE BARRELS!"}},
    CueLine{Cue::PatchStuck, {Bear, "THEY'VE PATCHED YOUR NOSE, ROOKIE. YOU CAN'T SHOOT PAST IT. SHOOT THROUGH IT."}},
    CueLine{Cue::Sentries, {Hale, "LINE THEM UP. ONE BEHIND THE OTHER. THEY SHOOT AT EACH OTHER AS WELL AS AT YOU."}},
    CueLine{Cue::OneSentry, {Kane, "THERE'S STILL ONE? IT SHOT AT ME THIS MORNING! AT ME! I'D ONLY KNOCKED!"}},
};

// ---------------------------------------------------------------- Roll Call

constexpr std::array kRollBrief{
    Speech{Bear, "KANE'S BOUGHT A SCOW OF SCRAP FROM THE WAR. THERE ARE FLIGHT RECORDERS IN IT, FROM ALL NINE SQUADRONS. HE'S THROWING THEM OUT."},
    Speech{Wren, "THESE ARE THE ONES FROM THE TAIL. A NAME AND A TIME, NO MORE. THE ONES WITH THE VOICES WERE NEVER FOUND."},
    Speech{Tanaka, "THEY'RE DEAD, BEAR. THEY WON'T KNOW."},
    Speech{Bear, "I TOWED HOME WHAT I COULD, AT THE END. I NEVER GOT TO THESE."},
};
constexpr std::array kRollReplies{
    Reply{"HOW DO I CATCH ONE?", {Tanaka, "FLY UNDER IT. YOUR GUNS WON'T HURT IT. THEIRS WILL."}},
    Reply{"WHY IS HE THROWING THEM OUT?", {Hale, "HE SAYS THE SCOW'S TOO HEAVY. HE'S NEVER MINDED HEAVY."}},
};
constexpr std::array kRollDebrief{
    Speech{Bear, "EIGHTY-ONE. THEY'RE ON THE EMPTY TABLES IN THE MESS, EACH WITH ITS OWN SQUADRON. NOBODY SITS THERE TONIGHT."},
    Speech{Wren, "EIGHT OF THE SQUADRONS ALL STOP WITHIN FOUR MINUTES. THAT'S NOT A BATTLE. BATTLES ARE UNTIDY."},
    Speech{Tanaka, "ONE OF THE FIFTH'S HAS MY NAME ON IT. I'M KEEPING THAT ONE."},
    Speech{Wren, "AND THERE'S NO TIME ON KANE'S. SOMEBODY HAS CUT IT OUT."},
    Speech{Hale, "READ ME THE NAMES, BEAR. YOU CAN LEAVE OUT THE TIMES."},
};
constexpr std::array kRollRadio{
    RadioCall{1, {Kane, "IT'S OLD JUNK, MARCUS! NOBODY NEEDS TO READ ANY OF IT! OVER THE SIDE!"}},
    RadioCall{2, {Bear, "THE RED ONES WITH SPIKES ARE HIS. HE'S MINED THE LOAD. SHOOT THOSE."}},
    RadioCall{4, {Bear, "HE'S TIPPING THEM OUT IN BUNDLES. GET UP THERE BEFORE THE STRAP GIVES."}},
    RadioCall{5, {Finch, "THE BOARD LISTS THESE AS NEVER FOUND. I TYPED THE LIST. NOBODY HAD LOOKED."}},
    RadioCall{7, {Hale, "GUNNERS FIRST. THEY'RE AIMING AT THE RECORDERS NOW, AND THE LAST ONES ARE OURS."}},
    RadioCall{8, {Bear, "OURS HAVE BEEN HIT BEFORE. THEY CAN TAKE ONE MORE. ONE."}},
};
constexpr std::array kRollMishap{
    Speech{Bear, "THAT WAS ONE OF OURS. I KNEW THE NAME ON IT. KEEP FLYING, ROOKIE."},
};
constexpr std::array kRollCues{
    CueLine{Cue::SquadronFound, {Bear, "THAT'S A WHOLE SQUADRON. NINE OUT OF NINE. KEEP THEM COMING."}},
    CueLine{Cue::ScowShaken, {Tanaka, "HIT THE SCOW AND MORE FALLS OUT. HE NEVER COULD PACK."}},
    CueLine{Cue::BundleBroke, {Wren, "THE STRAP'S GONE! THEY'RE GOING EVERYWHERE! GET THE LOW ONES FIRST!"}},
    CueLine{Cue::LastThrown, {Hale, "THERE'S ONE MORE. THAT'S KANE'S, FROM WHEN HE FLEW WITH US. BRING IT ANYWAY."}},
};

// ---------------------------------------------------------------- Both Wings

constexpr std::array kWingsBrief{
    Speech{Wren, "I'M BUILDING A FIFTH SHIP. SO FAR IT HAS A NOSE, AN ENGINE AND A SEAT. TODAY IT GETS WINGS. I'LL BE OUTSIDE."},
    Speech{Hale, "KANE CAN COUNT TO FIVE. HE WANTS US KEPT AT FOUR, AND HE'S ON HIS WAY. COME IN, WREN."},
    Speech{Wren, "NO. SORRY. IF I LEAVE IT NOW IT'LL NEVER BE STRAIGHT. TELL THEM TO SHOOT SOMEWHERE ELSE."},
    Speech{Bear, "SHE HAS A WELDER AND THIRTY METRES OF LINE. NO GUN. NO ENGINE. SO SHE HAS US, ROOKIE."},
};
constexpr std::array kWingsReplies{
    Reply{"WHERE DID YOU FIND TWO WINGS?", {Wren, "IN A YARD I'D ALREADY SEARCHED. TWICE. THEY WERE SIDE BY SIDE, AND THERE WAS NO DUST ON THEM."}},
    Reply{"WHO'S GOING TO FLY IT?", {Wren, "NOBODY. IT WAS BROKEN AND I WAS WALKING PAST. THAT'S ALL IT IS."}},
};
constexpr std::array kWingsDebrief{
    Speech{Wren, "IT FLEW! ELEVEN SECONDS! THEN THE ENGINE REMEMBERED HOW OLD IT IS. BEAR'S GONE OUT TO GET IT."},
    Speech{Tanaka, "I WATCHED IT TURN. AN EMPTY SHIP DOESN'T TURN LIKE THAT. WHO HAD THE REMOTE?"},
    Speech{Wren, "I DID. IT WAS ONLY A TEST. IT DOESN'T COUNT AS FLYING."},
    Speech{Wren, "THE NUMBERS ON THE WINGS ARE ONE APART. MADE THE SAME DAY, AND SOMEBODY KEPT THEM TOGETHER FOR TWELVE YEARS."},
    Speech{Hale, "THEN SOMEBODY TOOK CARE OF THEM. LEAVE IT AT THAT, WREN. IT'S A GOOD SHIP."},
};
constexpr std::array kWingsRadio{
    RadioCall{1, {Wren, "THEY SHOOT AT WHOEVER'S CLOSEST. COULD THAT BE YOU? SORRY. PLEASE."}},
    RadioCall{2, {Kane, "FIVE SHIPS, MARCUS? YOU'VE ONLY GOT FOUR PILOTS! I'D KNOW! I USED TO BE ONE!"}},
    RadioCall{4, {Wren, "THEY HIT MY PARTS RACK! THE RIGHT WING'S DRIFTING OFF IN BITS! BRING ME ANY OF THEM!"}},
    RadioCall{5, {Tanaka, "SHOOT A THIEF AND IT LETS GO. WORKS ON BEAR TOO, AT BREAKFAST."}},
    RadioCall{7, {Hale, "THEY'RE GOING FOR HER LINE NOW. SHE CAN'T WORK WITH A TORCH ON IT. GET THEM OFF."}},
    RadioCall{8, {Finch, "THE BOARD ASKS WHO WILL FLY THE FIFTH SHIP. I HAVE WRITTEN: NOT DECIDED."}},
};
constexpr std::array kWingsMishap{
    Speech{Wren, "THAT'S ELEVEN TIMES I'VE STOPPED. I'M NOT CROSS. THE WELD'S A BIT CROSS."},
};
constexpr std::array kWingsCues{
    CueLine{Cue::WrenHides, {Wren, "I'M FINE! I'M BEHIND THE WING! I'LL START AGAIN WHEN MY HANDS DO!"}},
    CueLine{Cue::SuitLow, {Bear, "THERE ARE TWO PATCHES LEFT ON THAT SUIT. GET BETWEEN THEM AND HER."}},
    CueLine{Cue::PartCaught, {Bear, "GOT IT ON THE ROPE? YOU'LL FEEL SLOW. THAT'S WHAT MY WHOLE LIFE'S LIKE."}},
    CueLine{Cue::PartGiven, {Wren, "THAT'S THE RIGHT ONE! THEY'RE ALL THE RIGHT ONE! KEEP THEM COMING!"}},
    CueLine{Cue::WingOn, {Wren, "THE LEFT WING'S ON, AND ITS GUN WORKS! IT PICKS ITS OWN TARGETS! I LIKE IT!"}},
    CueLine{Cue::PartStolen, {Wren, "THAT THING'S GOT A PIECE OF MY WING! DON'T LET IT GO UP WITH IT!"}},
};

// ---------------------------------------------------------------- Keeping Count

constexpr std::array kCountBrief{
    Speech{Hale, "KANE HAS BEACONS ALL ALONG THIS LANE. THE DAY WE GO FOR HIM, THEY'LL TELL HIM. SO TONIGHT WE PUT THEM OUT."},
    Speech{Wren, "THEY READ EVERY SHIP THAT GOES BY, LOOK IT UP AND CALL IT IN. HE GETS THE CALL IN A MINUTE, UNLESS YOU KEEP CUTTING IT OFF."},
    Speech{Tanaka, "TWO SHIPS, ONE LANE, THREE HEATS. A BEACON COUNTS FOR WHOEVER PUTS IT OUT. I WANT TO KNOW EXACTLY HOW MUCH BETTER I AM."},
    Speech{Hale, "KEEP YOUR SCORE. I'M ONLY COUNTING SHIPS."},
};
constexpr std::array kCountReplies{
    Reply{"WHAT DO I GET IF I WIN?", {Tanaka, "A SMALLER CATEGORY. I'LL THINK OF ONE ON THE WAY."}},
    Reply{"WHY DO YOU ALWAYS KEEP SCORE?", {Tanaka, "THE LAST PEOPLE WHO COUNTED ME GOT IT WRONG."}},
};
constexpr std::array kCountDebrief{
    Speech{Wren, "I'VE GOT THE LOG OUT OF THE MAST. IT READ EVERY SHIP IN THE LANE TONIGHT. IT SAYS THERE WAS ONE."},
    Speech{Tanaka, "THEN IT CAN'T COUNT. I WAS THERE. I WAS IN FRONT."},
    Speech{Wren, "IT LOOKS THEM UP IN A LIST FROM THE END OF THE WAR. YOU ARE IN IT. SOMEBODY HAS CROSSED YOU OUT."},
    Speech{Hale, "TWO WENT OUT AND TWO CAME BACK. I STOOD AT THE WINDOW. SIT DOWN, KIRA. YOUR SOUP'S GETTING COLD."},
};
constexpr std::array kCountRadio{
    RadioCall{1, {Kane, "THERE'S A SHIP IN MY LANE! ONE SHIP? MARCUS, YOU'RE NOT EVEN TRYING!"}},
    RadioCall{2, {Tanaka, "RIGHT BEHIND ME YOU'LL GO FASTER. I'M ONLY SAYING SO IT'S A FAIR RACE."}},
    RadioCall{4, {Wren, "THEY'RE ALL AFTER YOU. NOTHING'S SO MUCH AS LOOKED AT TANAKA. IS THAT NORMAL?"}},
    RadioCall{5, {Kane, "MY BEACONS HAVE STOPPED TALKING! SEND MESSENGERS! TELL THEM TO TELL ME!"}},
    RadioCall{7, {Tanaka, "THEY DON'T SHOOT AT ME BECAUSE THEY KNOW BETTER. WRITE THAT DOWN, WREN."}},
    RadioCall{9, {Hale, "WALLS, AND THESE ONES MOVE. THE MAST'S AT THE END. IT SHOUTS LOUDEST OF ALL."}},
    RadioCall{11, {Finch, "THE BEACONS REPORT ONE SHIP. I CAN SEE TWO. I HAVE ASKED THEM TO LOOK AGAIN."}},
};
constexpr std::array kCountCues{
    CueLine{Cue::LeftLit, {Wren, "THAT ONE'S STILL LIT! IT'S CALLING HIM! EVERY ONE YOU LEAVE SAVES HIM THREE SECONDS!"}},
    CueLine{Cue::RunnerHere, {Hale, "BEHIND YOU. A MESSENGER. STAY UP HIGH WITH IT OR IT'LL OUTRUN YOUR GUNS."}},
    CueLine{Cue::RunnerAway, {Hale, "IT'S AWAY. THAT COSTS US EIGHT SECONDS. GET THEM BACK."}},
    CueLine{Cue::HeatWon, {Tanaka, "THAT HEAT'S YOURS. MOST BEACONS, UNDER THIRTY, IN SOMEBODY ELSE'S LANE. WELL DONE."}},
    CueLine{Cue::HeatLost, {Tanaka, "MINE. I'D TELL YOU BY HOW MANY, BUT YOU LOOK BUSY."}},
    CueLine{Cue::MastInSight, {Wren, "THE MAST! ITS LAMPS HAVE SHUTTERS! ONLY SHOOT THEM WHILE THEY'RE OPEN!"}},
};

// ---------------------------------------------------------------- The Ninth Seat

constexpr std::array kSeatBrief{
    Speech{Wren, "THE WINGS. THE FUEL PUMP. THE LEFT PEDAL. EVERY PART I EVER NEEDED TURNED UP IN A YARD I'D ALREADY BEEN THROUGH."},
    Speech{Tanaka, "I SAW A SHIP GO INTO THE OLD YARD AN HOUR AGO. NO NAME, NO RADIO, ONE SMALL LIGHT. FLIES WELL. VERY WELL."},
    Speech{Hale, "FOLLOW IT, ROOKIE. DON'T CROWD IT AND DON'T SHOOT. HALF OF WHAT'S IN THAT YARD IS ONLY SWITCHED OFF."},
    Speech{Wren, "IF YOU SEE WHO IT IS, DON'T TELL ME. I THINK I'D RATHER BE TOLD BY THEM."},
};
constexpr std::array kSeatReplies{
    Reply{"DO YOU KNOW WHO IT IS, MARCUS?", {Hale, "I KNOW HOW THEY FLY. IT ISN'T THE SAME THING. KEEP YOUR LAMP OFF THE SLEEPERS."}},
    Reply{"WHAT IF THEY SEE ME?", {Tanaka, "THEY WILL. THE TRICK IS TO LOOK LIKE SOMEBODY WHO ISN'T IN A HURRY."}},
};
constexpr std::array kSeatDebrief{
    Speech{Wren, "IT'S A PILOT'S SEAT, SEWN BY HAND. THERE WERE TWO BARS ON THE HEADREST. SOMEBODY HAS UNPICKED THEM AND SEWN ON A NINE."},
    Speech{Bear, "TWO BARS. I'VE SEEN THOSE BEFORE. ON YOUR NEW WINGS, WREN, UNDER THE PAINT."},
    Speech{Wren, "I KNOW WHAT THEY ARE, BEAR. THERE'S A NOTE PINNED TO IT. IT SAYS TO CHECK THE LEFT PEDAL. THAT'S ALL IT SAYS."},
    Speech{Hale, "PUT IT IN YOUR SHIP, WREN. IT'LL FIT. AND LEAVE THE LIGHT ON OVER THE DOOR TONIGHT."},
    Speech{Finch, "ALL EIGHT ACES REPORT TO THE BOARD AT MIDNIGHT. LAST NIGHT SEVEN DID. I AM NOT TO SAY WHO DIDN'T, SO I HAVE SAID THAT."},
};
constexpr std::array kSeatRadio{
    RadioCall{1, {Hale, "NOT TOO CLOSE, NOT TOO FAR. YOU'RE A LIGHT BEHIND THEM. BE A QUIET ONE."}},
    RadioCall{2, {Bear, "THOSE BLUE EYES ARE MACHINES, ASLEEP. SHINE ON ONE FOR LONG AND IT GETS UP."}},
    RadioCall{4, {Tanaka, "GUNS WAKE THEM TOO. PATROLS GO AWAY IF YOU LET THEM. IT HURTS TO SAY SO."}},
    RadioCall{5, {Wren, "IT STOPPED BY EVERY SHIP WITH OUR PAINT ON IT. DID YOU SEE? ONLY FOR A SECOND."}},
    RadioCall{7, {Bear, "I CARRIED PEOPLE OUT OF HERE ONCE. IT WAS A HANGAR THEN. MIND THE WALLS."}},
    RadioCall{9, {Hale, "THOSE LIGHTS ON POLES ARE KANE'S. GO BY BEHIND THEM, WHILE THEY LOOK AWAY."}},
    RadioCall{11, {Finch, "THE BOARD ASKS WHO IS OUT THERE. I AM TO SAY NOBODY. I HAVE ASKED: WHICH ONE?"}},
};
constexpr std::array kSeatCues{
    CueLine{Cue::QuarryBolts, {Hale, "YOU'VE SCARED THEM. KEEP BACK, AND KEEP YOUR SHOTS WELL AWAY FROM THEM."}},
    CueLine{Cue::QuarryDark, {Tanaka, "LIGHTS OUT. LOOK FOR THE GLOW BEHIND THE ENGINE, OR PUT YOUR LAMP ON IT."}},
    CueLine{Cue::SignalLow, {Wren, "THE SIGNAL'S GOING! GO UP! GET THEM BACK IN SIGHT! PLEASE!"}},
    CueLine{Cue::SleeperWakes, {Bear, "THAT ONE'S AWAKE NOW. DEAL WITH IT AWAY FROM THE OTHERS."}},
    CueLine{Cue::Watched, {Kane, "SOMEBODY'S IN MY YARD! WAKE EVERYTHING! NOBODY STEALS MY SCRAP! I STOLE IT!"}},
    CueLine{Cue::CrateLeft, {Hale, "THEY'VE LEFT SOMETHING. LET THEM GO, ROOKIE. GO AND SEE WHAT IT IS."}},
};

// ---------------------------------------------------------------- Blackout

constexpr std::array kDarkBrief{
    Speech{Wren, "I FOUND WHAT RUNS KANE'S GUNS. IT'S A RELAY FROM THE WAR, THE SIZE OF A STREET, AND IT'S STILL WARM."},
    Speech{Tanaka, "WE FLEW PAST ONE OF THOSE ONCE. WE WERE TOLD TO LEAVE IT ALONE. NOBODY SAID WHY."},
    Speech{Hale, "TURN IT OFF, AND THERE'S ONLY KANE LEFT. FOLLOW THE CABLES. DON'T SHOOT WHAT'S LIT UNTIL IT'S DARK."},
    Speech{Bear, "I ONCE FIXED A STOVE THAT WAY. I STILL CAN'T FEEL THIS THUMB."},
};
constexpr std::array kDarkReplies{
    Reply{"WHAT IF I HIT A LIVE ONE?", {Wren, "ONCE IS NOTHING. KEEP AT IT AND IT ALL COMES BACK AT YOU. LOOK FOR THE HOLE IN IT."}},
    Reply{"WHO BUILT IT?", {Wren, "THE PLATE'S BEEN TAKEN OFF. FOUR SCREW HOLES, VERY NEAT. SOMEBODY BROUGHT THE RIGHT TOOL."}},
};
constexpr std::array kDarkDebrief{
    Speech{Wren, "IT WASN'T ONLY POWER. THERE WAS A SIGNAL ON THE LINE, THE SAME ONE OVER AND OVER, TO EVERY MACHINE IN THE LANE."},
    Speech{Tanaka, "THE MOMENT IT STOPPED, THEY SHOT EACH OTHER. THEY COULDN'T TELL WHO WAS ON THEIR SIDE."},
    Speech{Wren, "SO SOMETHING TELLS THEM. AND IF YOU CAN TELL THEM WHO, YOU CAN TELL THEM WHO NOT."},
    Speech{Hale, "WRITE IT DOWN, WREN. ALL OF IT. AND DON'T SEND IT TO ANYBODY."},
};
constexpr std::array kDarkRadio{
    RadioCall{1, {Wren, "THREE CIRCUITS, TWO GUNS ON EACH. THE CABLE THAT'S LIT RUNS BACK TO ITS FUSE."}},
    RadioCall{3, {Kane, "IS THAT YOU ON MY ROOF? COME DOWN FROM THERE! THAT'S AN ANTIQUE!"}},
    RadioCall{5, {Wren, "A RING ROUND THE CORE, WITH GAPS IN IT. ITS SHOTS HAVE TO USE THEM TOO."}},
    RadioCall{7, {Finch, "THE BOARD HAS NO RECORD OF A RELAY HERE. THE PAGE FOR IT IS THERE. IT IS EMPTY."}},
    RadioCall{9, {Wren, "THREE LOCKS, AND THEY MEND THEMSELVES. BREAK ALL THREE BEFORE THE FIRST IS BACK."}},
    RadioCall{11, {Kane, "LEAVE IT ON! YOU DON'T KNOW WHAT IT DOES! I DON'T KNOW WHAT IT DOES!"}},
};
constexpr std::array kDarkCues{
    CueLine{Cue::FuseBlown, {Wren, "THAT'S ITS FUSE! THE GUNS ON THAT CABLE ARE COLD. QUICK, BEFORE THE SPARE COMES IN!"}},
    CueLine{Cue::PowerBack, {Wren, "ANOTHER FUSE HAS TAKEN OVER. FIND THE LIT CABLE AGAIN."}},
    CueLine{Cue::CircuitOut, {Tanaka, "BOTH GUNS GONE. THAT CIRCUIT'S DEAD FOR GOOD."}},
    CueLine{Cue::PowerSurge, {Wren, "THAT WAS STILL LIVE! IT'S COMING BACK AT YOU! GET INTO THE GAP!"}},
    CueLine{Cue::RingLive, {Wren, "TWO OF THE PLATES ARE LIVE NOW. THE BRIGHT ONES. DON'T FEED THEM."}},
    CueLine{Cue::RingTwo, {Hale, "A SECOND RING, TURNING THE OTHER WAY. WAIT FOR THE GAPS TO MEET. THEY ALWAYS DO."}},
    CueLine{Cue::RingInside, {Bear, "YOU CAN VISIT IN THERE. YOU CAN'T STAY. IT'S CHARGING UP!"}},
    CueLine{Cue::LockBroken, {Tanaka, "ONE OPEN. DON'T ADMIRE IT. NEXT."}},
    CueLine{Cue::LockMended, {Wren, "THE FIRST ONE'S SHUT AGAIN. START WITH THE ONE THAT'S FURTHEST AWAY."}},
    CueLine{Cue::CoreOpen, {Hale, "IT'S OPEN. EVERYTHING YOU HAVE, ROOKIE. NOW."}},
    CueLine{Cue::CoreShut, {Tanaka, "IT SHUT. FINE. WE KNOW WHERE THE LOCKS ARE."}},
    CueLine{Cue::RelayDark, {Wren, "IT'S OUT! WAIT. WHAT ARE THEY DOING? THEY'RE SHOOTING AT EACH OTHER!"}},
};

// ---------------------------------------------------------------- Straight Through

constexpr std::array kThroughBrief{
    Speech{Bear, "THERE'S A TOWN BEHIND KANE'S LANE. TWO HUNDRED MINERS AND THEIR KIDS. I FLY THEM FOOD EVERY WEEK."},
    Speech{Wren, "KANE PUT TOLL GATES ACROSS IT ON MONDAY. THERE'S A WAY ROUND. IT TAKES NINE DAYS."},
    Speech{Bear, "THEY HAVE BREAD FOR THREE. SO IT'S STRAIGHT THROUGH. THREE FREIGHTERS, AND I'M IN THE FIRST."},
    Speech{Hale, "FREIGHTERS HAVE NO GUNS, ROOKIE. STAY CLOSE AND THEY KEEP MOVING. LEAVE, AND THEY STOP."},
};
constexpr std::array kThroughReplies{
    Reply{"WHY DO THEY STOP?", {Bear, "BECAUSE I TOLD THEM TO. NOBODY FLIES ALONE OUT HERE. I'VE SEEN HOW THAT ENDS."}},
    Reply{"WHY NOT PAY THE TOLL?", {Bear, "WE DID. THE FIRST TIME, HE TOOK THE MONEY. THE SECOND TIME, HE TOOK THE FLOUR."}},
};
constexpr std::array kThroughDebrief{
    Speech{Tanaka, "THERE WAS A WOMAN AT THE TABLE WHO FLEW FOR THE OTHER SIDE. SHE STILL HAS THE JACKET."},
    Speech{Bear, "NICE WOMAN. SHE ASKED ME WHOSE MACHINES THOSE WERE, AT LANTERN."},
    Speech{Wren, "THEIRS. EVERYBODY KNOWS THAT. WHY WOULD SHE ASK YOU?"},
    Speech{Bear, "THE BREAD'S STILL WARM, WREN. HAVE SOME."},
};
constexpr std::array kThroughRadio{
    RadioCall{1, {Bear, "ALL THREE OUT OF THE GATE. SLOW AND STEADY. DON'T RUN OFF ON US, ROOKIE."}},
    RadioCall{3, {Wren, "THE ONE ON THE LEFT HAS THE FLOUR. THE ONE ON THE RIGHT HAS THE WATER."}},
    RadioCall{5, {Kane, "THIS IS MY LANE, TOMAS! EVERYBODY PAYS! ESPECIALLY YOU!"}},
    RadioCall{7, {Tanaka, "CLEAR THE GATE BEFORE THEY GET TO IT. ITS GUNS CAN'T REACH THEM FROM UP THERE."}},
    RadioCall{9, {Bear, "ONE OF OURS HAS A HOLE IN THE ENGINE. WE'LL GO ON WITH THE REST. DON'T LEAVE HER."}},
    RadioCall{11, {Finch, "THE TOWN HAS ASKED FOR YOU NINE TIMES TODAY. I AM ONLY MEANT TO COUNT SHIPS."}},
};
constexpr std::array kThroughCues{
    CueLine{Cue::ConvoyWaits, {Bear, "WE'VE STOPPED. TAKE YOUR TIME, BUT NOT TOO MUCH OF IT."}},
    CueLine{Cue::Boarded, {Wren, "RAIDER ALONGSIDE! IT'S CUTTING ITS WAY IN! GET IT OFF THERE!"}},
    CueLine{Cue::FreighterLost, {Bear, "SHE'S GONE. THE CREW'S OUT. KEEP THE OTHERS TOGETHER."}},
    CueLine{Cue::GateAhead, {Tanaka, "TOLL GATE. THE CURTAIN STOPS EVERY SHOT. FLY THROUGH IT AND SHOOT FROM INSIDE."}},
    CueLine{Cue::CurtainHit, {Wren, "NOTHING GETS THROUGH THAT CURTAIN. NOTHING BUT A SHIP."}},
    CueLine{Cue::GateOpen, {Bear, "IT'S OPEN! PUT IT ON MY BILL, VIKTOR!"}},
    CueLine{Cue::EngineOut, {Wren, "HER ENGINE'S CUT OUT. GIVE HER A FEW SECONDS, AND DON'T LET THEM NEAR."}},
    CueLine{Cue::BearTurns, {Bear, "I'M NOT LEAVING HER OUT HERE. COMING BACK. MOVE OVER, ROOKIE."}},
};

// ---------------------------------------------------------------- Bring It Back

constexpr std::array kBringBrief{
    Speech{Wren, "BEAR ANSWERED A DISTRESS CALL AN HOUR AGO. THERE WAS NOBODY THERE. IT WAS A MINE, AND NOW HIS ENGINE'S DEAD."},
    Speech{Tanaka, "KANE SENT THAT CALL. HE DIDN'T HAVE TO SEND IT TO ANYONE. HE KNOWS BEAR GOES TO EVERY ONE."},
    Speech{Hale, "THEN WE GO TO THIS ONE. TAKE THE LINE, ROOKIE. BRING HIM BACK THE WAY HE'D BRING YOU."},
    Speech{Bear, "DON'T HURRY. MY SHIELD STILL WORKS. IF SOMETHING'S IN YOUR WAY, SWING ME AT IT. I MEAN THAT."},
};
constexpr std::array kBringReplies{
    Reply{"ARE YOU HURT, BEAR?", {Bear, "ONLY MY RECORD. I'VE NEVER BEEN ON THIS END OF THE ROPE BEFORE. THE VIEW'S VERY GOOD."}},
    Reply{"WHY GO, IF IT LOOKED WRONG?", {Bear, "THEY ALL LOOK WRONG. SOMEBODY'S IN TROUBLE. YOU GO, AND THEN YOU FIND OUT."}},
};
constexpr std::array kBringDebrief{
    Speech{Wren, "THREE FUEL LINES, ONE COOLANT PUMP, AND A HOLE I CAN PUT MY HEAD IN. YOU FLEW HOME ON A SHIELD AND A ROPE, BEAR."},
    Speech{Bear, "I WAS FLOWN HOME. PUT IT ON MY BILL. NO, WAIT. I'M THE ONE WHO KEEPS THE BILL."},
    Speech{Wren, "WHAT STARTED IT? GOING OUT FOR EVERY CALL?"},
    Speech{Bear, "GOING OUT FOR NO CALL. NOBODY SENT ME THAT NIGHT. THERE WAS SOMEBODY OUT IN THE ICE ALL THE SAME. NINE HOURS, AND STILL SWEARING."},
    Speech{Tanaka, "HE'S TIRED. HE TELLS THAT ONE WHEN HE'S TIRED. GO TO BED, BEAR. I'LL TAKE YOUR WATCH."},
};
constexpr std::array kBringRadio{
    RadioCall{1, {Bear, "I'M THE ONE THAT ISN'T MOVING. COME CLOSE AND THE HOOK DOES THE REST."}},
    RadioCall{3, {Hale, "HE GOES WHERE YOU'VE JUST BEEN. FLY A CURVE AND HE FLIES A WIDER ONE."}},
    RadioCall{5, {Tanaka, "RAIDERS, WITH TORCHES. THEY WANT THE LINE, NOT YOU. SHOOT THEM OFF IT."}},
    RadioCall{7, {Bear, "THEY'RE LOOKING RIGHT AT ME. I WAVED. IT DIDN'T HELP."}},
    RadioCall{9, {Kane, "HE CAME! HE ALWAYS COMES! LET'S SEE WHO COMES FOR THE ONE WHO COMES FOR HIM!"}},
    RadioCall{11, {Wren, "I CAN SEE YOU BOTH ON THE SCOPE. KEEP COMING. THE KETTLE'S ON."}},
};
constexpr std::array kBringCues{
    CueLine{Cue::Hooked, {Bear, "THAT'S ME ON. TAKE IT STEADY. OR DON'T. I'VE NOTHING BREAKABLE LEFT."}},
    CueLine{Cue::HookedAgain, {Bear, "GOT ME. I WAS STARTING TO THINK ABOUT MY LIFE. LET'S NOT DO THAT AGAIN."}},
    CueLine{Cue::TowSwings, {Bear, "HA! DID YOU SEE THAT? FAST ENOUGH, AND MY SHIELD DOESN'T EVEN FEEL IT!"}},
    CueLine{Cue::TowShieldDown, {Wren, "HIS SHIELD'S OUT! KEEP HIM CLEAR FOR A FEW SECONDS AND IT'LL COME BACK!"}},
    CueLine{Cue::LineCut, {Hale, "BEAR'S LOOSE! GET CLOSE AND HOOK HIM AGAIN, BEFORE HE'S TOO FAR OUT!"}},
    CueLine{Cue::MinesAhead, {Bear, "A CHAIN OF MINES! DROP DOWN PAST ME, SO THAT I'M IN FRONT. I'LL GO IN FIRST."}},
    CueLine{Cue::MinesPlated, {Tanaka, "DON'T WASTE SHOTS ON THOSE. THEY'RE PLATED. ONE GOOD KNOCK SETS THEM OFF."}},
    CueLine{Cue::MinesOpened, {Bear, "KNOCK KNOCK! THERE'S YOUR GAP. GO THROUGH IT WHILE IT'S THERE!"}},
};

// ---------------------------------------------------------------- Victory Lap

constexpr std::array kLapBrief{
    Speech{Kane, "PEOPLE OF KANE'S MOON! WELCOME TO MY THOUSANDTH VICTORY LAP! THERE ARE SEATS! THERE ARE SNACKS!"},
    Speech{Tanaka, "HE'S SOLD TICKETS. ROW A COSTS TWENTY. I'M NOT SAYING HOW I KNOW."},
    Speech{Hale, "THE VICTORY IS THE BIGGEST SHIP IN THIS LANE, AND HE WANTS TO BE SEEN IN IT. SO HE'LL COME RIGHT AT YOU."},
    Speech{Kane, "MARCUS! YOU BROUGHT THE ROOKIE! PUT THEM WHERE EVERYONE CAN SEE. THIS PART IS EDUCATIONAL."},
};
constexpr std::array kLapReplies{
    Reply{"DID ANYONE ELSE BUY A TICKET?", {Bear, "I BOUGHT TWO. ONE'S FOR THE SANDWICHES."}},
    Reply{"DOES HE HAVE A WEAK SPOT?", {Hale, "APPLAUSE."}},
};
constexpr std::array kLapDebrief{
    Speech{Kane, "I LET YOU WIN. IT TOOK EVERYTHING I HAD."},
    Speech{Finch, "THE BOARD NOW RANKS YOU NINTH. THERE IS ALSO A TELEGRAM FROM GENERAL THORNE. WELL FLOWN. THAT'S ALL IT SAYS."},
    Speech{Bear, "HE'S ON THE HOOK. KANE, STOP WAVING. THEY'VE ALL GONE HOME."},
    Speech{Kane, "NINTH! AND DID MARCUS SAY WHERE THE OTHER EIGHT SQUADRONS WENT? ASK HIM, ROOKIE. ASK HIM ABOUT LANTERN."},
    Speech{Hale, "TOW HIM IN, BEAR. HE'LL WANT HIS SUPPER."},
};
constexpr std::array kLapRadio{
    RadioCall{1, {Kane, "MY OPENING ACT, EVERYBODY! THEY CAN'T HEAR YOU, BUT CLAP ANYWAY!"}},
    RadioCall{3, {Finch, "THIS IS THE BOARD. I AM TO SAY THAT KANE IS WINNING. THERE. I HAVE SAID IT."}},
    RadioCall{4, {Hale, "LIGHTS. SHOOT THEM OUT, ROOKIE. ANY YOU LEAVE HIM, HE'LL FIGHT YOU WITH."}},
    RadioCall{5, {Tanaka, "I COULD HIT THOSE LIGHTS FROM HERE. HALE SAYS THEY'RE YOURS. I SAID IT ANYWAY."}},
    RadioCall{6, {Hale, "MOVE. KANE'S NEXT, AND HE AIMS AT WHERE YOU ARE. SO BE SOMEWHERE ELSE."}},
};
constexpr std::array kLapCues{
    CueLine{Cue::LightsOut, {Kane, "WHO TURNED OFF MY LIGHTS? THE CROWD CAN'T SEE ME! THIS IS A SAFETY MATTER!"}},
    CueLine{Cue::LightsLeft, {Kane, "THERE'S STILL A LIGHT ON! POINT IT AT THE ROOKIE! THE OTHER ROOKIE! THAT ONE!"}},
};

// What he says as a gun breaks and as each phase ends. Above all he wants Hale to be watching.
constexpr std::array<Speech, kBossCues> kLapBoss{
    Speech{Kane, "MIND THE PAINT! THAT COAT TOOK A MONTH! MARCUS, TELL THEM ABOUT THE PAINT!"},
    Speech{Kane, "WHO NEEDS GUNS? LADIES AND GENTLEMEN, THE VICTORY LAP! WAVE, EVERYBODY!"},
    Speech{Kane, "THAT WAS THE REHEARSAL. NOW THE FINALE. ARE YOU WATCHING, MARCUS?"},
};

constexpr std::array kStories{
    MissionStory{"tryouts", {kTryoutsBrief, kTryoutsReplies}, {kTryoutsDebrief}, kTryoutsRadio,
                 "SHOWING OFF WITHOUT A LICENCE.", 310, {}, {}, {}, kTryoutsCues},
    MissionStory{"home_field", {kHomeFieldBrief, kHomeFieldReplies}, {kHomeFieldDebrief}, kHomeFieldRadio,
                 "BEING AT HOME WHEN WE CALLED.", 640, {}, kHomeFieldGuns},
    MissionStory{"special_delivery", {kDeliveryBrief, kDeliveryReplies}, {kDeliveryDebrief}, kDeliveryRadio,
                 "HANDLING EGGS AT SPEED.", 375, {}, {}, kDeliveryMishap},
    MissionStory{"fill_her_up", {kFillUpBrief, kFillUpReplies}, {kFillUpDebrief}, kFillUpRadio,
                 "LOITERING WITH INTENT TO REFUEL.", 420, {}, {}, kFillUpMishap},
    MissionStory{"late_for_dinner", {kDinnerBrief, kDinnerReplies}, {kDinnerDebrief}, kDinnerRadio,
                 "SPEEDING. WE KNOW ABOUT THE STEW.", 265},
    MissionStory{"crossfire", {kCrossfireBrief, kCrossfireReplies}, {kCrossfireDebrief}, kCrossfireRadio,
                 "BURNING A DEPOT THAT IS NOT THERE.", 480, {}, {}, {}, kCrossfireCues},
    MissionStory{"roll_call", {kRollBrief, kRollReplies}, {kRollDebrief}, kRollRadio,
                 "REMOVING RUBBISH WITH NAMES ON IT.", 440, {}, {}, kRollMishap, kRollCues},
    MissionStory{"both_wings", {kWingsBrief, kWingsReplies}, {kWingsDebrief}, kWingsRadio,
                 "OWNING ONE SHIP TOO MANY.", 460, {}, {}, kWingsMishap, kWingsCues},
    MissionStory{"keeping_count", {kCountBrief, kCountReplies}, {kCountDebrief}, kCountRadio,
                 "TURNING OFF SOMEBODY ELSE'S LIGHTS.", 470, {}, {}, {}, kCountCues},
    MissionStory{"ninth_seat", {kSeatBrief, kSeatReplies}, {kSeatDebrief}, kSeatRadio,
                 "FOLLOWING NOBODY WITHOUT A PERMIT.", 520, {}, {}, {}, kSeatCues},
    MissionStory{"blackout", {kDarkBrief, kDarkReplies}, {kDarkDebrief}, kDarkRadio,
                 "TURNING OFF THE LIGHTS OF A CITIZEN.", 460, {}, {}, {}, kDarkCues},
    MissionStory{"straight_through", {kThroughBrief, kThroughReplies}, {kThroughDebrief}, kThroughRadio,
                 "FEEDING PEOPLE WITHOUT A PERMIT.", 380, {}, {}, {}, kThroughCues},
    MissionStory{"bring_it_back", {kBringBrief, kBringReplies}, {kBringDebrief}, kBringRadio,
                 "REMOVING A WRECK WITH A MAN IN IT.", 420, {}, {}, {}, kBringCues},
    MissionStory{"victory_lap", {kLapBrief, kLapReplies}, {kLapDebrief}, kLapRadio,
                 "DENTING A SHIP AND ITS OWNER.", 2'200, kLapBoss, {}, {}, kLapCues},
};

// What winning a mission again is wanted for, in turn.
constexpr std::array<std::pair<std::string_view, std::int64_t>, 4> kAgain{{
    {"AGGRAVATED SHOWING OFF.", 90},
    {"WINNING IT AGAIN. WE HAD FILED IT.", 70},
    {"REPEATED EXCELLENCE. STOP THAT.", 110},
    {"THE SAME CRIME. WE KEPT THE FORM.", 85},
}};

}  // namespace

std::string_view speaker_name(Speaker who) {
    switch (who) {
        case Hale: return "COMMANDER HALE";
        case Tanaka: return "TANAKA";
        case Bear: return "BEAR";
        case Wren: return "WREN";
        case Dov: return "DOV";
        case Finch: return "AMBROSE FINCH";
        case Kane: return "VIKTOR KANE";
    }
    return "";
}

std::string_view speaker_face(Speaker who) {
    switch (who) {
        case Hale: return "face_hale";
        case Tanaka: return "face_tanaka";
        case Bear: return "face_bear";
        case Wren: return "face_wren";
        case Dov: return "face_dov";
        case Finch: return "face_finch";
        case Kane: return "face_kane";
    }
    return "";
}

std::span<const MissionStory> stories() { return kStories; }

const MissionStory* find_story(std::string_view mission_id) {
    const auto it = std::ranges::find(kStories, mission_id, &MissionStory::id);
    return it == kStories.end() ? nullptr : &*it;
}

const Speech* radio_call(std::string_view mission_id, int wave) {
    const MissionStory* story = find_story(mission_id);
    if (story == nullptr) {
        return nullptr;
    }
    const auto it = std::ranges::find(story->radio, wave, &RadioCall::wave);
    return it == story->radio.end() ? nullptr : &it->line;
}

const Speech* boss_call(std::string_view mission_id, BossCue cue) {
    const MissionStory* story = find_story(mission_id);
    const auto at = static_cast<std::size_t>(cue);
    return story == nullptr || at >= story->boss.size() ? nullptr : &story->boss[at];
}

const Speech* gun_call(std::string_view mission_id, int gun) {
    const MissionStory* story = find_story(mission_id);
    const auto at = static_cast<std::size_t>(gun);
    return story == nullptr || at >= story->guns.size() ? nullptr : &story->guns[at];
}

const Speech* mishap_call(std::string_view mission_id) {
    const MissionStory* story = find_story(mission_id);
    return story == nullptr || story->mishap.empty() ? nullptr : &story->mishap.front();
}

const Speech* cue_call(std::string_view mission_id, Cue cue) {
    const MissionStory* story = find_story(mission_id);
    if (story == nullptr) {
        return nullptr;
    }
    const auto it = std::ranges::find(story->cues, cue, &CueLine::cue);
    return it == story->cues.end() ? nullptr : &it->line;
}

Charge mission_charge(const MissionSpec& spec, const FlightReport& flight) {
    if (flight.wins == 1) {
        if (const MissionStory* story = find_story(spec.id)) {
            return {std::string(story->charge), story->amount};
        }
    }
    if (flight.wins > 0) {
        if (flight.wins == 5) {
            return {"FIFTH WIN. YOU MAY KEEP THE PEN.", 5};
        }
        if (flight.hull_hits == 0) {
            return {"NOT ONE SCRATCH. MOST SUSPICIOUS.", 150};
        }
        if (flight.hull_left == 1) {
            return {"FLYING WHAT WAS LEFT OF A SHIP.", 130};
        }
        const auto& [text, amount] = kAgain[static_cast<std::size_t>(std::max(flight.wins - 2, 0)) % kAgain.size()];
        return {std::string(text), amount};
    }
    switch (flight.loss) {
        case MissionState::Loss::None: break;  // left early
        case MissionState::Loss::ShipLost: return {"LITTERING. ONE WHOLE SHIP.", 240};
        case MissionState::Loss::StationLost: return {"MISPLACING A STATION.", 180};
        case MissionState::Loss::OutOfParcels: return {"REFUSING DELIVERY. REPEATEDLY.", 60};
        case MissionState::Loss::AlarmRaised: return {"SETTING OFF AN ALARM. SLOWLY.", 55};
        case MissionState::Loss::QuarryLost: return {"LOITERING IN A SCRAPYARD AT NIGHT.", 35};
        case MissionState::Loss::OutOfTime: return {"SIGHTSEEING DURING A DOGFIGHT.", 45};
        case MissionState::Loss::OrderLost: return {"SPILLING A LORRY.", 130};
        case MissionState::Loss::ConvoyLost: return {"SPILLING A LOT OF FLOUR.", 90};
        case MissionState::Loss::BearAdrift: return {"LITTERING. WITH A LARGE MAN.", 85};
        case MissionState::Loss::WrenIn: return {"KEEPING AN ENGINEER OUT TOO LONG.", 75};
        case MissionState::Loss::RecordersLost: return {"LITTERING WITH MILITARY RECORDS.", 70};
        case MissionState::Loss::BearDown: return {"RETURNING A BEAR IN PIECES.", 170};
    }
    return {};
}

std::string amount_text(std::int64_t amount) {
    std::string text = std::to_string(amount);
    const std::size_t digits_from = amount < 0 ? 1 : 0;
    for (std::size_t at = text.size(); at > digits_from + 3;) {
        at -= 3;
        text.insert(at, 1, ',');
    }
    return text;
}

}  // namespace shooter
