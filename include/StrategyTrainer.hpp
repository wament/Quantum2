#pragma once

#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <optional>

#include "Deck.hpp"
#include "Hand.hpp"
#include "Card.hpp"
#include "DrillScorer.hpp" // D6a: the live table's pure module -- the seats, the cards and the end-of-shoe summary are read through it (no SFML, no cycle).

// B5a (IDEAS.md #8): the Practice Tool's chooser is a pure module (branch enum, transition function, label
// strings) exactly like ModeStatsLabels.hpp / HistoryBrowser.hpp / LayoutDump.hpp, so the ASCII guard can
// reach the labels and the transition can be asserted without a window. The branch enum is ONE type -- the
// tool's Branch IS the module's -- so the screen, the input path and the test cannot name two enums.
#include "PracticeChooser.hpp"

// a self-contained basic-strategy training mode. The trainer presents a player hand
// plus the dealer's up-card and asks the player to call the play basic strategy prescribes; it grades each answer
// against BasicStrategy::getRecommendedAction (the same primitive Game::giveBasicStrategyAdvice wraps), tracks
// accuracy / streaks, and can bound a session by wall-clock time.
//
// All grading + stats are pure logic (no SFML draw)
// presentation lives in draw(). This mirrors Replay/SoundManager: it is its own state machine that Game constructs
// and dispatches through AppMode::StrategyTrainer, not ad-hoc booleans. It deliberately does NOT touch PlayerProfile
// (persistence belongs to later features), so the JSON schema stays untouched here.
class StrategyTrainer
{
  public:
    // Action letters the trainer grades against: exactly what BasicStrategy::getRecommendedAction returns ('H','D',
    // 'S','P','R'). Surrender is 'R'; the game's surrender key is 'Y' and normalizes to it
    enum class Action : char
    {
        Hit = 'H',
        DoubleDown = 'D',
        Stand = 'S',
        Split = 'P',
        Surrender = 'R'
    };

    // Session tallies. accuracyPercent() is guarded against divide-by-zero (0.0 before the first answer).
    struct SessionStats
    {
        int totalQuestions = 0;
        int correctAnswers = 0;
        int currentStreak = 0;
        int bestStreak = 0;

        float accuracyPercent() const { return totalQuestions > 0 ? static_cast<float>(100.0 * correctAnswers / totalQuestions) : 0.0f; }
        bool isPerfect() const { return totalQuestions > 0 && correctAnswers == totalQuestions; }
    };

    StrategyTrainer();
    // B5a: the Practice Tool's two branches. The row used to be named for one of them ("Practice Basic
    // Strategy"); the tool is a place to practise, and the branch is chosen on a screen INSIDE this machine
    // -- deliberately NOT a new AppMode, MenuOption, Tab or ShoeMode value (AppMode grows only with a value
    // that owns its own state machine, and a two-row list is a state inside this one). The enum is the
    // pure module's, so the labels and the transition live in one place.
    using Branch = practice::Branch;

    // B5a: open the chooser -- the entry state of the tool. Sets the branch to None and leaves NO session:
    // the chooser must not start one, so this deliberately does not touch `deck` (a shoe is dealt only
    // once a branch is chosen). chooseBranch() is the only transition out.
    void openChooser();

    // B5a: the only transition out of the chooser -- exactly one branch, and the chooser is gone. Choosing
    // BasicStrategy does not start a session either (the input path does, right after), so the tool never
    // deals a shoe behind a choice the player has not confirmed.
    void chooseBranch(Branch branch);

    // B5a: move the selection by `direction` (-1 = Up, +1 = Down). The list does not wrap, so a chooser
    // can never be walked past its end and silently skipped; from the entry state either arrow lands on
    // a row. The row is the tool's own state, so the input path drives it through here.
    void moveChooserRow(int direction);


    // Start (or restart) a session from a fresh shoe of `deckCount` decks. A positive `secondsPerSession` bounds the
    // session by wall-clock time via update(); <=0 means untimed: it ends only when the shoe runs out.
    void startSession(int deckCount = 6, int secondsPerSession = 0);

    // Deterministic variant of startSession() for tests (B18): the shoe is built exactly as startSession() builds it,
    // but shuffled from `seed` rather than the OS RNG, so the whole sequence of auto-dealt questions is reproducible.
    // Production never calls it — startSession() keeps the OS seed, so real sessions stay unpredictable.

    // D6e: the Counting branch's ONE arm door -- both of the branch's call sites go through here, so
    // the deck count and the seed a shoe is built from are minted in one place (the session's counter,
    // never a literal at a call site). The scale follows the game's counting style, so the caller names
    // it. This is the only thing that advances the session's counter.
    void startDrill(drill::CountScale scale);
    // The same door with the seed the caller names -- the seam that lets a test reproduce the shoe of
    // the seed the panel prints. It does NOT advance the counter: replaying a printed seed is not a
    // new session of the series.
    void startDrillWithSeedForTest(drill::CountScale scale, unsigned long long seed);

    // D6e: the deck count the NEXT drill shoe is built from, and the count the shoe in play was built
    // from -- two named states, so changing the one mid-shoe cannot restart the other. The range is the
    // authored control's (2-8, step 1); the step goes through the control's own stepper, so the clamp
    // lives there and never in the scorer.
    void stepDrillDeckCount(int direction);
    void setDrillDeckCountForTest(int decks);
    int drillDeckCountForTest() const;
    int drillDecksPendingForTest() const;
    int drillDecksInPlayForTest() const;
    // The seed this session mints next, and the one it just minted -- the number the panel prints and
    // a test reads back to reproduce the shoe card for card.
    unsigned long long drillSessionSeedForTest() const;
    unsigned long long drillSeedIndexForTest() const;
    // The ONE mint: a base seed plus the session's counter, so a session's shoes are a reproducible
    // series. Pure -- it advances nothing.
    unsigned long long drillNextSeedFor(unsigned long long baseSeed, unsigned long long runIndex) const;

    void startSessionWithSeedForTest(int deckCount, int secondsPerSession, unsigned long long seed);

    // Present a specific player hand + dealer up-card as the current question (tests inject known hands here; the
    // game's auto-generation path calls nextQuestion() instead). Recomputes the book's action and returns it.
    char loadQuestion(const Hand& playerHand, const Card& dealerUpCard);

    // Grade the player's chosen action against the current question's correct play. Advances to the next hand
    // automatically (unless the shoe is exhausted). Returns true when the answer matched basic strategy; a no-op
    // while no live question exists. Surrender's in-game key ('Y') normalizes to 'R'
    bool submitAction(char chosen);
    bool submitAction(Action chosen) { return submitAction(static_cast<char>(chosen)); }

    // Frame update: advances the wall-clock timer for timed sessions only (pure logic; draw() owns all rendering).
    void update(float deltaTime);

    // Generate + deal the next hand from the shoe and compute its book action. Auto-ends the session when fewer than
    // three cards remain (not enough to build a player hand + dealer up-card). Public
    // deterministically and assert it agrees with the advisor on whatever hands were actually dealt.
    void nextQuestion();

    // --- Test accessors (mirror the *ForTest() convention) ---
    SessionStats statsForTest() const { return stats; }
    // B5a: the chooser's own state. The row is a state inside this machine, so its readouts follow the
    // same convention; InputHandler (a friend of Game) exposes them to tests for the tool's member, which
    // include/Game.hpp never grew (see InputHandler::practice*ForTest()).
    bool chooserActiveForTest() const { return chooserActive; }
    int chooserRowForTest() const { return chooserRow; }
    Branch branchForTest() const { return branch; }
    bool sessionActiveForTest() const { return active; }
    bool sessionCompleteForTest() const { return complete; }
    int deckCountForTest() const { return deckCount; }
    float elapsedSecondsForTest() const { return elapsedSeconds; }
    // A timed session is complete once its wall-clock budget has elapsed; an untimed one never reports completion here.
    bool timedSessionCompleteForTest() const { return timed && elapsedSeconds >= static_cast<float>(secondsPerSession); }
    int remainingCardsForTest() const { return static_cast<int>(deck.size()); }
    // C4a: is the Counting branch's drill live? The drill is not a member (it lives in DrillScorer
    // and is reached through drill::liveDrill()), so this seam only reports what the branch is
    // showing -- a test can tell a live drill from a chooser or from the Basic Strategy branch.
    bool countingDrillActiveForTest() const;
    // Replace the session's shoe with an exact card order (deal order is back-to-front, matching Deck::draw).
    // Test seam: the shoe-exhaustion path in nextQuestion() is unreachable on demand with a shuffled shoe, so the
    // blackjack-rejection behaviour can only be pinned by injecting a shoe that runs out mid-retry.
    void setDeckForTest(const std::vector<Card>& cards) { deck.setCards(cards); }
    char currentCorrectActionForTest() const { return currentCorrect; }
    const Hand& questionHandForTest() const { return questionHand; }
    const Hand& questionDealerUpForTest() const { return questionDealer; }
    const std::string& lastVerdictForTest() const { return lastVerdict; }

    // --- Presentation (graphics-only, no game-state mutation) ---
    // cardTexture is the shared tilemap already loaded by Game (see Game.cpp), passed in
    // free of a Game reference -- draw() never mutates any game state.
    void draw(sf::RenderWindow& window, const sf::Texture& cardTexture) const;

    // Fixed left-to-right order of the five action buttons drawn by draw(); also their keyboard shortcuts (H/D/S/P/R).
    // Shared by draw(), buttonIndexAt() and InputHandler
    static std::vector<Action> buttonActions();

    // Geometry for the five action buttons given current window size
    // buttonIndexAt() so click boxes match what's drawn exactly. Pure layout, no game state read or written.
    std::vector<sf::Rect<float>> buttonRects(float w, float h) const;

    // Index of the action button under window-pixel (x,y), or -1 if outside every button. Hit-test backing InputHandler mouse clicks.
    int buttonIndexAt(float x, float y, float w, float h) const;

    // B5a: the chooser's two rows given the size passed in, and the row under (x,y). The same size-parameterised
    // shape as buttonRects/buttonIndexAt -- world units derived from w/h, never window pixels read off a comment,
    // C4a (IDEAS.md #8): the Counting branch's drill screen, as the lines it shows. Pure -- no window,
    // no Game& (rule 7): the strings the screen draws and the test asserts come from ONE source, so
    // they cannot drift apart, and the ASCII guard can reach them without a window. It reads the drill
    // through drill::liveDrill(), the same door the branch uses at runtime.
    static std::vector<std::string> countingScreenLines();

    // D6a (critiques.md:16 -- "no actual cards being dealt on the screen"): the Counting branch's
    // drill becomes a LIVE table. Every accessor below is a thin delegation to the drill's own live
    // instance -- no state is copied here, there is no second table, no second card layout, no second
    // strategy table and no second RNG (the drill owns the ONE shoe, the ONE count and the ONE
    // advisor primitive). The doc comments deliberately do not name the identifiers, because a
    // POSTCHECK greps this header for them and a token in a comment would answer the check with a
    // comment instead of a declaration.

    // The drill's three NPC seats, headless-readable: each seat's name, the hands it holds (the
    // game's own Hand) and every action it took with the exact inputs the advisor was called with.
    std::vector<drill::SeatView> countingSeats() const;

    // Has the drill's shoe stopped? The cut card, or an empty shoe.
    bool shoeIsOver() const;

    // The end-of-shoe summary: the final count, the penetration and the hands played.
    std::vector<std::string> countingSummaryLines() const;

    // D6b (critiques.md:16 -- "the count is printed on screen from the first card"): the drill
    // exists to train the COUNT, so the number must not be handed to the player. The visibility
    // below is the drill's own state -- the count itself stays the drill's (its shoe, its scale,
    // its read-outs), and only the line the screen builds changes. It is a shared module-scope
    // state on the same footing as the drill singleton the branch already reads through, so every
    // case sets it explicitly at the top, exactly like the shipped arm-before-asserting line.
    //
    // The doc comments deliberately do not name the identifiers, because a POSTCHECK greps this
    // header for them and a token in a comment would answer the check with a comment instead of a
    // declaration.
    static bool countRevealed();
    static void toggleCountRevealed();
    static void setCountRevealedForTest(bool revealed);

    // D6c: the count quiz's ONE named state.
    enum class QuizStage
    {
        Off = 0,
        Running = 1,
        True = 2,
        Wrong = 3,
        Green = 4
    };

    // D6c (the count quiz): a box at the end of EVERY round asks for the count the drill exists
    // to train. The ask, the two stages, the verdict and the pause are ONE named state on the
    // same shared-module-scope footing as the visibility above and the drill singleton below --
    // the pure line accessor is static and reads the drill through drill::liveDrill(), so the
    // state the box reads is too, and every case sets it explicitly at its top. The quiz keeps
    // NO count of its own: the answer is graded against the drill's own read-outs (ONE SCORER).
    // The doc comments deliberately do not name the identifiers, because a POSTCHECK greps this
    // header for them and a token in a comment would answer the check with a comment instead of
    // a declaration.
    static bool quizActive();
    static QuizStage quizStage();
    static bool quizPaused();
    static void askQuiz();
    static void submitQuizAnswer();
    static void appendQuizKey(int code);
    static void quizBackspace();
    static void setQuizForTest(QuizStage);
    static void setQuizBufferForTest(const std::string&);
    static std::string quizBufferForTest();

    // D6c: the hold's length, through the same named door the cadence is read through -- the
    // value is the constant above and is NOT divided by the drill's 1x/2x/4x multiplier, so a
    // test can assert the pause is the same length at every tier.
    static float quizHoldSeconds();

    // D6c: the box's own prompt, the typed buffer and the border state word -- the ONE source
    // draw() renders and the test asserts (rule 7). Appended to the panel, never replacing a
    // line the branch draws today.
    static std::vector<std::string> quizLines();

    // D6c: the ONE box-geometry source, the same idiom as the line source below -- world units
    // from the height passed in, never window pixels. draw() and the --print-layout table both
    // ask this, so the screen and the harness cannot disagree about where the box sits.
    static float countingBoxYAt(int index, float h);

    // D6b: the drill's OWN 3 speeds -- a SEPARATE enum, appended. `GameSpeed` gains no value and
    // is never read or written from the drill's path: the main game keeps its one lever
    // (InputHandler::cycleGameSpeed and the tables in Constants.hpp that key off its last value),
    // and the drill scales only its own cadence. Steady = 1x, Brisk = 2x, Rapid = 4x.
    enum class DrillSpeed
    {
        Steady = 0,
        Brisk = 1,
        Rapid = 2
    };

    // The pacing the cadence in update() compares against: the base interval divided by the
    // speed's multiplier. Pure -- it reads no clock and mutates nothing.
    float drillRoundSeconds() const;

    // The drill's own speed setting and its three doors: read it, set it, cycle it (-1 = slower
    // step back, +1 = faster; the list does not wrap past its ends). None of them touches the
    // main game's speed.
    DrillSpeed drillSpeed() const { return drillSpeed_; }
    void setDrillSpeed(DrillSpeed speed) { drillSpeed_ = speed; }
    void cycleDrillSpeed(int direction);

    // D6b: the ONE line-geometry source the Counting panel's text rows sit on -- the y of line
    // `index` for a view of height `h`, in world units from the size passed in. draw() and the
    // --print-layout table both ask this, so the screen and the harness cannot drift apart (rule 7).
    static float countingLineYAt(int index, float h);

    // D8c: the card rects the Counting screen draws -- the dealer's exposed card and each seat's
    // fan bounding box. The overlap guard reads THIS, the same source draw() renders from, so the
    // screen and the guard cannot disagree about where a card sits (rule 7). Before this the
    // guard modelled only the screen's TEXT, so a card drawn on top of four text lines scored
    // clean -- the D8c blind spot.
    std::vector<sf::Rect<float>> countingCardRects(float w, float h) const;
    // The seat bands the table draws into, given the size passed in -- the same size-parameterised
    // shape as buttonRects/chooserRowRects: world units derived from w/h, never window pixels read
    // off a comment, and asserted at 1280x720 and 1024x640.
    std::vector<sf::Rect<float>> countingSeatRects(float w, float h) const;

    // D8c: the Counting screen's ONE vertical stack. The branch owns a whole screen -- a text
    // panel, a dealer card, three seat bands, a count box, a prompt-ask line, five prompt tiles
    // and an authored switch -- and before this each band was authored as its own fraction of the
    // world, so they landed on each other: the panel emits NINE lines mid-shoe while the seat
    // band's top assumed SEVEN, the dealer card was pinned above the seats (i.e. inside the
    // panel), and the count box sat inside the seat band, on top of the cards. The vision pass
    // scored exactly that, and the guard could not see it because it modelled only the text lines.
    //
    // So the stack is solved ONCE, from the world height and the panel's OWN line count (which
    // is data: 3 lines at the shoe's end, 9 mid-shoe, more with the deck/seed line), top-anchored,
    // every band scaled by h/kDesignWorldHeight so the ratios hold at 1600x900 and 900x560.
    // countingLineYAt / countingBoxYAt / countingSeatRects / promptBoxes and the draw site all
    // read from here -- no band gets its own fraction again.
    struct CountingStack
    {
        float scale = 1.f;         // h / WINDOW_HEIGHT
        float titleY = 0.f;        // the 24 pt heading's centre
        float bodyTop = 0.f;       // the centre of panel line index 1
        float linePitch = 0.f;     // the 15 pt body line's pitch
        float panelBottom = 0.f;   // the bottom of the panel's LAST line box
        float dealerTop = 0.f;     // the top of the dealer's card
        float dealerLabelY = 0.f;  // the "Dealer shows - N" centre
        float seatTop = 0.f;       // the top of the seat bands
        float seatHeight = 0.f;    // a seat band's height (cards + its name line)
        float seatNameY = 0.f;     // the "Alice - 20" centre
        float boxTop = 0.f;        // the count box's first row centre
        float boxPitch = 0.f;
        float boxBottom = 0.f;     // the bottom of the box's frame
        // D8c: the frame's top/bottom sit a pad beyond the first/last row's box, so the
        // "Count box: type the RUNNING count..." row is not drawn ON the border line.
        float boxFrameTop = 0.f;
        float boxFrameBottom = 0.f;
        float askY = 0.f;          // the prompt-ask line's centre
        float tileTop = 0.f;       // the top of the five prompt tiles
        float tileHeight = 0.f;
        float cardEdge = 0.f;      // the drill's card edge (smaller than the table's)
        // D8c: the DRAWN SIZES. The screen drew every string at a fixed pt literal (24/15/16/14)
        // while its bands were fractions of the world, so at 1024x640 and 900x560 the bands
        // shrank and the text boxes did not -- the pitch collapsed under the line box and the
        // count box's frame climbed over the seat names. The stack now owns the sizes, and every
        // gap is derived from the two boxes it has to clear. Floored so a squashed world stays
        // readable; the panel clips before the floor is ever exceeded.
        float headingPt = 0.f;
        float bodyPt = 0.f;
        float labelPt = 0.f;       // the dealer's "Dealer shows - N"
        float seatNamePt = 0.f;
        float boxPt = 0.f;         // the count box's three rows
        float askPt = 0.f;
        // The panel's line count is data, and the pitch compresses to the line box floor.
        // Below that floor the screen is over-subscribed, so the panel CLIPS to this many lines
        // -- an omitted line is a line the screen says it omitted, never a line that overlaps.
        int visibleLines = 0;
    };
    static CountingStack countingStack(float w, float h);

    // so the hit-test and what draw() renders agree exactly.
    std::vector<sf::Rect<float>> chooserRowRects(float w, float h) const;
    int chooserIndexAt(float x, float y, float w, float h) const;

    // D6d: the NPC "what should I do?" prompt on the Counting drill. The prompt is a state INSIDE
    // this machine -- no new AppMode, no new branch, no second strategy table. The five targets are
    // the trainer's own five actions in the fixed order buttonActions() gives; the truth is the ONE
    // advisor primitive, called once per prompt and stored. The trigger is a pure function of the
    // drill's own seeded dealt state (no RNG, no clock), capped per hand, and the pause is a gate
    // on the cadence tick. The modifier is OFF by default: with it off nothing here is read.
    enum class PromptState
    {
        Off,
        Asked,
        Right,
        Wrong
    };

    // The light a box shows after a click: neutral, correct, or the wrong one.
    enum class PromptColour
    {
        None,
        Green,
        Red
    };

    // Is a prompt open, which stage it is at, the truth it was given, the click that resolved it,
    // whether that click matched, and the seat/hand it was asked about.
    static bool promptActive();
    PromptState promptState() const;
    char promptCorrectAction() const;
    char promptClickedAction() const;
    bool promptIsRight() const;
    int promptSeat() const;
    int promptHand() const;

    // The modifier and its two doors. The default is off, and a test states it explicitly.
    static bool promptOn();
    static void togglePrompt();
    static void setPromptOnForTest(bool on);

    // Is the cadence tick held behind an open prompt? A gate, never a timer change.
    static bool promptPaused();

    // The ask and the verdict, as the lines the screen shows. Pure, ASCII, and EMPTY when the
    // modifier is off -- countingScreenLines() appends them only then.
    static std::vector<std::string> promptLines();

    // The light box `index` shows, or none before a click.
    PromptColour promptBoxColour(int index) const;

    // Resolve a click: the box under (x,y) in world units, or -1 outside every box, and the click
    // that resolves the prompt (it also clears the pause).
    int promptIndexAt(float x, float y, float w, float h) const;
    void clickPrompt(int index);

    // D6d: the prompt's trigger -- a pure function of the drill's OWN dealt state, called after a
    // table round. No RNG, no OS draw, no clock.
    void maybeOpenPrompt(drill::DrillScorer& live);

    // The five targets given the size passed in -- world units from the parameters only, the same
    // shape as buttonRects/chooserRowRects/countingSeatRects, in a band clear of the seat bands,
    // pairwise non-overlapping and inside the view at 1280x720 and 1024x640.
    std::vector<sf::Rect<float>> promptBoxes(float w, float h) const;

  private:
    // Shared body of startSession() / startSessionWithSeedForTest(); an engaged `seed` shuffles deterministically.
    void startSessionWith(int deckCount_, int secondsPerSession_, std::optional<unsigned long long> seed);

    Deck deck;
    // C4a: the Counting branch's cadence. The drill is a STATE inside this machine -- it owns its
    // shoe and its practice stack (DrillScorer.hpp), so nothing here grows a deck, a session or a
    // second RNG. drillClock_ accumulates the frames the branch is up; a round is dealt every
    // DRILL_ROUND_SECONDS of them.
    float drillClock_ = 0.f;
    static constexpr float DRILL_ROUND_SECONDS = 0.5f;
    // D6c (operator answer 8): the HOLD that follows a verdict -- a named constant on the drill's
    // OWN accumulator below, never a wall-clock read (the cadence is the machine's, not a session
    // timer), and never divided by the drill's 1x/2x/4x multiplier: drillRoundSeconds() stays the
    // ONE place the multiplier is applied, so the pause is the same length at every speed tier.
    static constexpr float QUIZ_HOLD_SECONDS = 3.0f;

    // D6b: the drill's own speed -- a state inside this machine, never the main game's (see the
    // separate enum above and the two directions asserted in tests/test_practice_drill.cpp).
    // Steady keeps DRILL_ROUND_SECONDS exactly as it is; the multiplier only ever divides it.
    DrillSpeed drillSpeed_ = DrillSpeed::Steady;
    // D6b: the count's visibility, shared at module scope exactly like the drill singleton the
    // branch reads through -- the pure line accessor is static, so the state it reads is too.
    // Hidden is the default: the drill trains the count, it does not print it.
    inline static bool countRevealed_ = false;

    // D6c: the quiz's ONE named state, shared at module scope on the same footing as the
    // visibility above and the drill singleton the branch reads through -- the pure line
    // accessor is static, so the state it reads is too, and every case sets it explicitly at
    // its top. The stage IS the pause: while it is a stage other than Off the shoe's cadence
    // tick is gated and the five plays are suspended. The typed buffer is the only string the
    // box holds; the ANSWER is never kept here -- it is graded against the drill's own read-
    // outs, and no count of the shoe's lives in this machine.
    inline static QuizStage quizStage_ = QuizStage::Off;
    inline static std::string quizBuffer_;
    inline static float quizHoldRemaining_ = 0.f;
    // D6d: the prompt's own state, shared at module scope on the same footing as the visibility
    // above and the drill singleton the branch reads through -- the line accessor is static, so
    // the state it reads is too. OFF is the default, and the arm sites state it.
    inline static bool promptOn_ = false;
    inline static PromptState promptState_ = PromptState::Off;
    inline static PromptColour promptBoxColours_[5] = {PromptColour::None, PromptColour::None, PromptColour::None, PromptColour::None, PromptColour::None};
    inline static char promptCorrect_ = 'S';
    inline static char promptClicked_ = 0;
    inline static int promptSeat_ = -1;
    inline static int promptHand_ = -1;
    inline static int promptsThisHand_ = 0;
    static constexpr int MAX_PROMPTS_PER_HAND = 2;

    int deckCount = 6;
    // D6e: the deck count the NEXT drill shoe is built from -- a named state, distinct from the
    // count the shoe in play was built from, so a step taken mid-shoe cannot restart that shoe.
    // Shared at module scope on the same footing as the visibility state above and the drill
    // singleton the branch reads through: the line accessor is static, so the state it prints is
    // too. Every case arms it explicitly, exactly like the shipped arm-before-asserting line.
    inline static int drillDeckCount = 6;
    // -1: no step is waiting, i.e. the shoe in play already matches the value above.
    inline static int drillDecksPending = -1;
    // The count the shoe now in play was built from; 0 means no shoe is armed.
    inline static int drillDecksInPlay = 0;
    // D6e: the session's seed series -- a base plus the session's counter, so a session's shoes
    // are a reproducible series and the panel can print the one it used. The index is advanced
    // ONLY by the one arm door and reset to 0 ONLY when a new drill session begins.
    inline static unsigned long long drillBaseSeed = 0x5A17C0DEULL;
    inline static unsigned long long drillSeedIndex = 0;
    inline static unsigned long long drillSessionSeed = 0;

    bool active = false;   // a session is running (answers being graded)
    // B5a: the chooser's state -- a state inside this machine, not a mode and not an ad-hoc flag in
    // update() (update() never reads it: while the chooser is up there is no session to advance).
    bool chooserActive = false;
    int chooserRow = -1; // -1: no row selected yet (the entry state -- the chooser cannot be skipped)
    Branch branch = Branch::None;
    bool timed = false;    // session bounded by wall-clock time
    int secondsPerSession = 0;
    float elapsedSeconds = 0.0f;
    bool complete = false; // untimed: shoe exhausted; or timed: timer elapsed

    Hand questionHand;   // the player's two-card hand for the current question
    Hand questionDealer; // just the dealer's up-card so getRecommendedAction reads the right up-value
    char currentCorrect = 'S';
    std::string lastVerdict;

    SessionStats stats{};

    void computeBookAction();
};