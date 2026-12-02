# Vision-QA report -- sprint 0.7

Model: `swift-1.5-iq3_s` (vision). Screens: 9 x 2 sizes = 18 shots, cropped to the window, in 18 batched call(s) (batch=0). **Verdict: FAIL** (critical=3 minor=5)

Soft gate: CRITICAL findings block sprint-complete; MINOR are advisory.

## statistics_leaks @ 1600x900  
- shot: `tools/visual_check/shots/qa_statistics_leaks_1600x900_crop.png`
- clean

## statistics_leaks @ 900x560  
- shot: `tools/visual_check/shots/qa_statistics_leaks_900x560_crop.png`
- clean

## statistics_profits @ 1600x900  
- shot: `tools/visual_check/shots/qa_statistics_profits_1600x900_crop.png`
- **CRITICAL** center content area -- Profits tab content area is empty (no data/rows displayed)

## statistics_profits @ 900x560  
- shot: `tools/visual_check/shots/qa_statistics_profits_900x560_crop.png`
- clean

## statistics_progress @ 1600x900  
- shot: `tools/visual_check/shots/qa_statistics_progress_1600x900_crop.png`
- clean

## statistics_progress @ 900x560  
- shot: `tools/visual_check/shots/qa_statistics_progress_900x560_crop.png`
- **MINOR** center content area -- Green line shows developer/placeholder copy 'the panel read the career history   no hands recorded' instead of proper UI text
- **MINOR** center content area -- Large empty vertical gap between the 'NO HANDS' row and the green status line; content is sparsely laid out

## simlab @ 1600x900  
- shot: `tools/visual_check/shots/qa_simlab_1600x900_crop.png`
- **CRITICAL** Center menu rows -- Text collision: 'Keep history: Off' overlaps directly with 'Bet policy (Flat / Kelly / RekoRamp) Flat'

## simlab @ 900x560  
- shot: `tools/visual_check/shots/qa_simlab_900x560_crop.png`
- **MINOR** center screen -- Text collision: 'Betting history stats' overlaps with 'Bet policy' row

## counting_drill @ 1600x900  
- shot: `tools/visual_check/shots/qa_counting_drill_1600x900_crop.png`
- **CRITICAL** entire screen -- Counting drill content absent: no cards, count box, or betting controls present; screen displays the Practice Tool selection menu instead of the counting_drill screen

## counting_drill @ 900x560  
- shot: `tools/visual_check/shots/qa_counting_drill_900x560_crop.png`
- clean

## tournament @ 1600x900  
- shot: `tools/visual_check/shots/qa_tournament_1600x900_crop.png`
- clean

## tournament @ 900x560  
- shot: `tools/visual_check/shots/qa_tournament_900x560_crop.png`
- **MINOR** center table (insurance arc) -- Small 'Tempo' label overlaps the curved 'INSURANCE' text
- **MINOR** top center header -- Typo/grammar in stage label 'No start the next stage'

## achievements @ 1600x900  
- shot: `tools/visual_check/shots/qa_achievements_1600x900_crop.png`
- clean

## achievements @ 900x560  
- shot: `tools/visual_check/shots/qa_achievements_900x560_crop.png`
- clean

## replay @ 1600x900  
- shot: `tools/visual_check/shots/qa_replay_1600x900_crop.png`
- clean

## replay @ 900x560  
- shot: `tools/visual_check/shots/qa_replay_900x560_crop.png`
- clean

## table @ 1600x900  
- shot: `tools/visual_check/shots/qa_table_1600x900_crop.png`
- clean

## table @ 900x560  
- shot: `tools/visual_check/shots/qa_table_900x560_crop.png`
- clean

