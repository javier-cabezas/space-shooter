#include "game/story.hpp"

#include <algorithm>
#include <array>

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
    RadioCall{1, {Tanaka, "THE LEFT IS MINE, ROOKIE. SO IS THE RIGHT. YOU CAN HAVE WHAT I MISS."}},
    RadioCall{3, {Wren, "YOUR ENGINE'S HOT. IT'S FINE. I'M FINE. DON'T LOOK AT THE GAUGE."}},
    RadioCall{5, {Bear, "THREE OF THEM ARE SHOOTING AT ME. GOOD. THAT'S THREE NOT SHOOTING AT YOU."}},
    RadioCall{7, {Kane, "STILL TEACHING CHILDREN, MARCUS? THIS LANE IS MINE NOW. I HAD SIGNS MADE."}},
    RadioCall{9, {Hale, "THAT WAS KANE. HE TALKS WHEN HE'S WORRIED. KEEP HIM WORRIED."}},
};

// ---------------------------------------------------------------- Opening Hours

constexpr std::array kHoursBrief{
    Speech{Mags, "THE TALLY WANTS THE STATION BY CLOSING TIME. SO WE'RE NOT CLOSING."},
    Speech{Anselm, "PARDON ME. ANSELM. I'M ON THE DOOR. I WOULD LIKE THERE TO BE A DOOR AFTERWARDS."},
    Speech{Mags, "WHATEVER GETS PAST YOU LANDS ON MY FLOOR. STAY BETWEEN THEM AND THE BAR. WE'LL BE IN HERE, VOTING."},
};
constexpr std::array kHoursReplies{
    Reply{"VOTING ON WHAT?", {Pell, "WHETHER TO HAVE A PLAN. IT IS THIRTEEN TO TWELVE AGAINST. IT HAS BEEN SINCE LUNCH."}},
    Reply{"I'LL HOLD THE DOOR.", {Anselm, "THAT IS MY JOB. BUT I'D BE GLAD OF THE COMPANY."}},
};
constexpr std::array kHoursDebrief{
    Speech{Anselm, "THEY LEFT WITHOUT THEIR FORMS. I PUT THEM IN A FOLDER. IT SEEMED RUDE NOT TO."},
    Speech{Pell, "C.I. AGAIN, ON ALL OF THEM. THAT CLERK HAS NEVER HAD A DAY OFF."},
    Speech{Mags, "HANDS UP FOR HAVING A PLAN. THERE WE ARE. IT ONLY TOOK A SIEGE."},
    Speech{Mags, "WE CAN'T PAY THE TALLY. SO WE ROB IT, ONE VAULT AT A TIME, UNTIL WE FIND OUR PAPERS. I'LL DO THE LETTERS."},
};
constexpr std::array kHoursRadio{
    RadioCall{1, {Anselm, "GOOD EVENING. WE ARE FULL. PLEASE FORM A QUEUE."}},
    RadioCall{3, {Pell, "FOURTEEN TO ELEVEN AGAINST. SOMEBODY CAME BACK FROM THE WASHROOM."}},
    RadioCall{5, {Constance, "THIS IS EVICTIONS. IS NOW A GOOD TIME?"}},
    RadioCall{7, {Mags, "THAT WAS THE GOOD SHELF. THE VOTE'S GONE QUIET."}},
};

// ---------------------------------------------------------------- The Tab

constexpr std::array kTabBrief{
    Speech{Mags, "ROBBERY COSTS MONEY. GUS LET HALF THE DOCK DRINK ON THE TAB. I'VE CALLED IT IN."},
    Speech{Pell, "I KEEP THE BOOK. TECHNICALLY NOBODY HAS EVER ASKED TO SEE IT. THEY WENT RATHER PALE."},
    Speech{Mags, "THEY'RE TOO EMBARRASSED TO STOP. THEY'LL THROW IT OUT OF THE HATCH GOING PAST. CATCH IT."},
    Speech{Anselm, "THE RED ONES ARE TALLY BILLS. PLEASE DON'T TOUCH THOSE. TOUCHING COUNTS AS A SIGNATURE."},
};
constexpr std::array kTabReplies{
    Reply{"DID GUS PAY HIS OWN?", {Pell, "HE SAID HE WOULD, RIGHT UP TO THE END. HE SAID IT VERY WELL."}},
    Reply{"COULD WE ASK NICELY?", {Mags, "THIS IS NICELY. YOU HAVEN'T SEEN PLAN C."}},
};
constexpr std::array kTabDebrief{
    Speech{Pell, "THAT CLOSES THE BOOK. I NEVER EXPECTED TO RULE THAT LINE. LET ME DO IT PROPERLY."},
    Speech{Mags, "SOMEBODY PUT IN DOUBLE AND LEFT NO NAME. THEY LOVED HIM, THE IDIOT."},
    Speech{Anselm, "ONE OF THE ENVELOPES IS FOR ME. IT SAYS NO HARD FEELINGS. I'D LIKE A MOMENT, IF I MAY."},
    Speech{Mags, "TAKE TWO. THEN WE'RE GOING SHOPPING FOR A DRILL."},
};
constexpr std::array kTabRadio{
    RadioCall{1, {Mags, "HERE COMES THE FIRST. BE NICE, HE'S SHY."}},
    RadioCall{2, {Anselm, "MIND THE RED ONES. I USED TO DELIVER THOSE. I'M SORRY."}},
    RadioCall{3, {Pell, "THAT ONE HAS OWED FOR A SANDWICH FOR SIX YEARS. WITH PICKLE."}},
};

// ---------------------------------------------------------------- Two Drink Minimum

constexpr std::array kDrinksBrief{
    Speech{Mags, "WE'RE DOWN TO ONE BARREL AND THE GIN NOBODY TALKS ABOUT. DOV'S MAKING A DELIVERY."},
    Speech{Dov, "TWO SUPPLY RINGS. YOU STAND IN THEM, I SEND THE BARRELS DOWN. FOUR HUNDRED. FOR HALFWAY, A FAVOUR."},
    Speech{Mags, "THAT MEANS WE'LL OWE HIM ONE. FROM DOV THAT'S THE CHEAP PRICE."},
    Speech{Dov, "STEP OUT AND THE RING DRAINS. I DON'T SET THE PRICE OF PHYSICS."},
};
constexpr std::array kDrinksReplies{
    Reply{"WHAT KIND OF FAVOUR?", {Dov, "SMALL IF YOU DON'T ASK. MEDIUM NOW."}},
    Reply{"CAN'T WE JUST PAY YOU?", {Dov, "IN WHAT, NOTES? NO NOTES. THEY GIVE ME A RASH."}},
};
constexpr std::array kDrinksDebrief{
    Speech{Dov, "TWO RINGS, BOTH FULL. ONE FAVOUR. I'VE SCRATCHED IT ON SOMETHING SOLID."},
    Speech{Pell, "TWENTY YEARS I'VE KNOWN THAT MAN. I HAVE NEVER ONCE SEEN HIM TAKE A NOTE."},
    Speech{Mags, "HE SAYS IT'S AN ALLERGY."},
    Speech{Pell, "YES. THAT IS WHAT HE SAYS."},
};
constexpr std::array kDrinksRadio{
    RadioCall{1, {Dov, "FIRST BARREL'S ON THE BEAM. STAND STILL. STILLER THAN THAT."}},
    RadioCall{2, {Mags, "DON'T STAND THAT STILL. THEY'VE SENT DARTS."}},
    RadioCall{4, {Constance, "THIS IS LICENSING. DO YOU HAVE A PERMIT FOR THAT RING? I CAN HOLD."}},
};

// ---------------------------------------------------------------- Last Orders

constexpr std::array kOrdersBrief{
    Speech{Mags, "THE LANE SHUTS TONIGHT AND STAYS SHUT TILL MONDAY. EVERYTHING WE ORDERED IS ON THE WRONG SIDE OF IT."},
    Speech{Constance, "HELLO. THIS IS LANE CONTROL. THE LANE WILL CLOSE IN TWO MINUTES AND FORTY-FIVE SECONDS."},
    Speech{Pell, "NINE O'CLOCK. WITH THEM IT IS ALWAYS NINE O'CLOCK."},
    Speech{Mags, "PLAN A IS BE QUICK. I DIDN'T HAVE TIME FOR A PLAN B."},
};
constexpr std::array kOrdersReplies{
    Reply{"CAN WE HAVE MORE TIME?", {Constance, "CERTAINLY. THERE IS A FORM. IT TAKES FOUR MINUTES."}},
    Reply{"HOW LONG HAVE I GOT?", {Mags, "LESS THAN WHEN YOU ASKED."}},
};
constexpr std::array kOrdersDebrief{
    Speech{Constance, "THE LANE IS NOW CLOSED. THANK YOU FOR BEING PROMPT. IT IS NOTICED."},
    Speech{Mags, "WAS THAT A COMPLIMENT? FROM LANE CONTROL?"},
    Speech{Pell, "THE SAME VOICE AS CONDOLENCES. THEY MUST BE SHORT OF STAFF. I'LL HAVE THE USUAL, PLEASE."},
    Speech{Mags, "YOU HAVEN'T OPENED THE LAST ONE, PELL. THE WAX IS STILL ON IT."},
};
constexpr std::array kOrdersRadio{
    RadioCall{1, {Mags, "THE BARGES ARE RIGHT BEHIND YOU. GO, GO."}},
    RadioCall{4, {Constance, "THIS IS LANE CONTROL. YOU ARE DOING VERY WELL. PLEASE STOP."}},
    RadioCall{7, {Pell, "I MAKE IT ALMOST NINE. DO HURRY. SOMEBODY SHOULD."}},
};

// ---------------------------------------------------------------- First Reminder

constexpr std::array kReminderBrief{
    Speech{Crabbe, "RECEIVER SECOND CLASS CRABBE HERE. YOUR STATION IS IN ARREARS AND I AM IN CHARGE. OF BOTH."},
    Speech{Crabbe, "MR STROUD OF SAFE HARBOUR ALWAYS CALLS IN PERSON. SO I AM CALLING. IN PERSON."},
    Speech{Anselm, "I KNEW THE LAST RECEIVER. HE KNOCKED, AT LEAST."},
    Speech{Mags, "THAT'S A LOT OF SHIP FOR ONE WORRIED MAN. PLAN A. TAKE IT APART."},
};
constexpr std::array kReminderReplies{
    Reply{"WHO'S STROUD?", {Crabbe, "FIRST CLASS! HE KNOWS EVERYBODY'S NAME! HE REPLIED TO MY LETTER! THAT IS NOT YOUR CONCERN."}},
    Reply{"IS THAT SHIP YOURS?", {Crabbe, "IT IS LEASED. PLEASE AVOID THE PAINT."}},
};
constexpr std::array kReminderDebrief{
    Speech{Crabbe, "THEY'LL BILL ME FOR THIS. DO YOU KNOW WHAT THEY CHARGE FOR A TOW? YES. I SUPPOSE YOU DO."},
    Speech{Mags, "SOMEBODY GET THAT MAN A GLASS OF WATER."},
    Speech{Pell, "HE BORROWED TO LEASE THE LICENCE. OUR DEBT WAS HOLDING UP HIS. IT IS DEBT ALL THE WAY UP."},
    Speech{Mags, "THEN WE GO UP. NEXT STOP, PAWN ROW. EVERYTHING THEY EVER TOOK FROM US IS FOR SALE THERE."},
};
constexpr std::array kReminderRadio{
    RadioCall{1, {Crabbe, "THESE ARE MY ASSOCIATES. THEY'RE ON LOAN. DO BE CAREFUL WITH THEM."}},
    RadioCall{3, {Crabbe, "THAT ONE HAD A DEPOSIT ON IT!"}},
    RadioCall{5, {Mags, "THESE ARE THE LAST OF HIS BORROWED FRIENDS. THEN IT'S HIM."}},
};

constexpr std::array kStories{
    MissionStory{"reading_of_the_will", {kTryoutsBrief, kTryoutsReplies}, {kTryoutsDebrief}, kTryoutsRadio,
                 "SHOWING OFF WITHOUT A LICENCE.", 310},
    MissionStory{"opening_hours", {kHoursBrief, kHoursReplies}, {kHoursDebrief}, kHoursRadio,
                 "DAMAGE TO OUR SHIPS BY YOUR DOOR.", 640},
    MissionStory{"the_tab", {kTabBrief, kTabReplies}, {kTabDebrief}, kTabRadio,
                 "UNDECLARED TIPS. WE COUNTED.", 375},
    MissionStory{"two_drink_minimum", {kDrinksBrief, kDrinksReplies}, {kDrinksDebrief}, kDrinksRadio,
                 "THIRST. NOT A RECOGNISED EMERGENCY.", 420},
    MissionStory{"last_orders", {kOrdersBrief, kOrdersReplies}, {kOrdersDebrief}, kOrdersRadio,
                 "SPEEDING. WE UNDERSTAND YOU WERE LATE.", 265},
    MissionStory{"first_reminder", {kReminderBrief, kReminderReplies}, {kReminderDebrief}, kReminderRadio,
                 "REPAIRS, 1 LEASED SHIP. PLEASE STOP.", 2'200},
};

}  // namespace

std::string_view speaker_name(Speaker who) {
    switch (who) {
        case Mags: return "MAGS";
        case Pell: return "PELL";
        case Anselm: return "ANSELM";
        case Dov: return "DOV";
        case Crabbe: return "CRABBE";
        case Hale: return "COMMANDER HALE";
        case Bear: return "BEAR";
        case Wren: return "WREN";
        case Tanaka: return "TANAKA";
        case Kane: return "VIKTOR KANE";
        case Constance: return "THE TALLY";  // nobody has met her: she is whichever office calls
    }
    return "";
}

std::string_view speaker_face(Speaker who) {
    switch (who) {
        case Mags: return "face_mags";
        case Pell: return "face_pell";
        case Anselm: return "face_anselm";
        case Dov: return "face_dov";
        case Crabbe: return "face_crabbe";
        case Hale: return "face_hale";
        case Bear: return "face_bear";
        case Wren: return "face_wren";
        case Tanaka: return "face_tanaka";
        case Kane: return "face_kane";
        case Constance: return "face_tally";
    }
    return "face_tally";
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

Charge mission_charge(const MissionSpec& spec, bool won, bool first, MissionState::Loss loss) {
    if (won) {
        const MissionStory* story = find_story(spec.id);
        return first && story != nullptr ? Charge{std::string(story->charge), story->amount}
                                         : Charge{"AGGRAVATED SHOWING OFF.", 90};
    }
    switch (loss) {
        case MissionState::Loss::None: break;  // left early
        case MissionState::Loss::ShipLost: return {"LITTERING. ONE WHOLE SHIP.", 240};
        case MissionState::Loss::StationLost: return {"MISPLACING A STATION.", 180};
        case MissionState::Loss::OutOfTabs: return {"CRIMINAL NEGLECT OF SHINY THINGS.", 60};
        case MissionState::Loss::OutOfTime: return {"SIGHTSEEING DURING A DOGFIGHT.", 45};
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
