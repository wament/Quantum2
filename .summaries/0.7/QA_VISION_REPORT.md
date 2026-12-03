# Vision-QA report -- sprint 0.7

Model: `swift-1.5-iq3_s` (vision). Screens: 9 x 2 sizes = 18 shots, cropped to the window, in 18 batched call(s) (batch=0). **Verdict: NEEDS-REVIEW** (critical=0 minor=5)

Soft gate: CRITICAL findings block sprint-complete; MINOR are advisory.

## statistics_leaks @ 1600x900  
- shot: `tools/visual_check/shots/qa_statistics_leaks_1600x900_crop.png`
- **MINOR** tab bar -- Tab underline line runs through the middle of inactive tab labels (Overview, Hands, Profits, Progress), while the active 'Leaks' underline sits below its text; text remains readable

## statistics_leaks @ 900x560  
- shot: `tools/visual_check/shots/qa_statistics_leaks_900x560_crop.png`
- clean

## statistics_profits @ 1600x900  
- shot: `tools/visual_check/shots/qa_statistics_profits_1600x900_crop.png`
- **MINOR** Tab bar (top, inactive tabs) -- Inactive tab labels (Overview, Hands, Progress, Leaks) have a horizontal underline line passing through the middle of the text, giving a strikethrough appearance

## statistics_profits @ 900x560  
- shot: `tools/visual_check/shots/qa_statistics_profits_900x560_crop.png`
- **MINOR** Tab bar, rightmost 'Leaks' tab -- Active tab underline (yellow) overlaps/crosses the 'Leaks' label text, unlike other tabs where the underline sits clearly below the text

## statistics_progress @ 1600x900  
- shot: `tools/visual_check/shots/qa_statistics_progress_1600x900_crop.png`
- clean

## statistics_progress @ 900x560  
- shot: `tools/visual_check/shots/qa_statistics_progress_900x560_crop.png`
- clean

## simlab @ 1600x900  
- shot: `tools/visual_check/shots/qa_simlab_1600x900_crop.png`
- clean

## simlab @ 900x560  
- shot: `tools/visual_check/shots/qa_simlab_900x560_crop.png`
- clean

## counting_drill @ 1600x900  
- shot: `tools/visual_check/shots/qa_counting_drill_1600x900_crop.png`
- clean

## counting_drill @ 900x560  
- shot: `tools/visual_check/shots/qa_counting_drill_900x560_crop.png`
- clean

## tournament @ 1600x900  
- shot: `tools/visual_check/shots/qa_tournament_1600x900_crop.png`
- clean

## tournament @ 900x560  
- shot: `tools/visual_check/shots/qa_tournament_900x560_crop.png`
- **MINOR** center table, INSURANCE arc -- Player name label 'Tempo' overlaps the 'INSURANCE' table text

## achievements @ 1600x900  
- shot: `tools/visual_check/shots/qa_achievements_1600x900_crop.png`
- clean

## achievements @ 900x560  
- shot: `tools/visual_check/shots/qa_achievements_900x560_crop.png`
- **MINOR** Center list -- Achievement description text is extremely small and difficult to read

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

