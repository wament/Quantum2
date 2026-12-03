# Vision-QA report -- sprint 0.7

Model: `swift-1.5-iq3_s` (vision). Screens: 9 x 2 sizes = 18 shots, cropped to the window, in 18 batched call(s) (batch=0). **Verdict: FAIL** (critical=1 minor=4)

Soft gate: CRITICAL findings block sprint-complete; MINOR are advisory.

## statistics_leaks @ 1600x900  
- shot: `tools/visual_check/shots/qa_statistics_leaks_1600x900_crop.png`
- clean

## statistics_leaks @ 900x560  
- shot: `tools/visual_check/shots/qa_statistics_leaks_900x560_crop.png`
- clean

## statistics_profits @ 1600x900  
- shot: `tools/visual_check/shots/qa_statistics_profits_1600x900_crop.png`
- **MINOR** tab bar -- Tab separator lines are drawn through the middle of the inactive tab labels (Overview, Hands, Progress, Leaks), colliding with the text

## statistics_profits @ 900x560  
- shot: `tools/visual_check/shots/qa_statistics_profits_900x560_crop.png`
- clean

## statistics_progress @ 1600x900  
- shot: `tools/visual_check/shots/qa_statistics_progress_1600x900_crop.png`
- clean

## statistics_progress @ 900x560  
- shot: `tools/visual_check/shots/qa_statistics_progress_900x560_crop.png`
- clean

## simlab @ 1600x900  
- shot: `tools/visual_check/shots/qa_simlab_1600x900_crop.png`
- **MINOR** center rows and bottom footer -- Low-contrast gray text (Keep history row and bottom help/footer line) is hard to read against the dark background

## simlab @ 900x560  
- shot: `tools/visual_check/shots/qa_simlab_900x560_crop.png`
- clean

## counting_drill @ 1600x900  
- shot: `tools/visual_check/shots/qa_counting_drill_1600x900_crop.png`
- clean

## counting_drill @ 900x560  
- shot: `tools/visual_check/shots/qa_counting_drill_900x560_crop.png`
- **CRITICAL** center screen -- Text is extremely small and unreadable
- **MINOR** center screen -- Text overlaps with cards

## tournament @ 1600x900  
- shot: `tools/visual_check/shots/qa_tournament_1600x900_crop.png`
- clean

## tournament @ 900x560  
- shot: `tools/visual_check/shots/qa_tournament_900x560_crop.png`
- clean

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
- **MINOR** top-left help/instructions row -- Separator carets in help line render as raised superscript glyphs, slightly misaligned with text baseline

## table @ 1600x900  
- shot: `tools/visual_check/shots/qa_table_1600x900_crop.png`
- clean

## table @ 900x560  
- shot: `tools/visual_check/shots/qa_table_900x560_crop.png`
- clean

