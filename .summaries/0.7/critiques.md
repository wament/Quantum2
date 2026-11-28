This is a list of changes I'd like to make, or bugs I found during testing. Here is the list, you can choose the order.


The simluation lab should run a new seed each time we re-run it. The chart is legible, the number labels are all stacked on top of eachother, and the height of the graph is 1:20 with the length. It needs to be resized to utilize the extra space, and be readable. 

On the statistics dashboard, the profits tab needs a scroll feature so we can view the full history in a better way. Currently the graph is difficult to read. There are segments where the line disappears, either from data corruption or from a problem with the charting method. I want the graphs to be labeled, the axis, the axis labels, the title should be bold, and when we scroll, the graph should resize to fit the new maximum.

On the statistics dashboard, the progress tab needs better coloring on the graphs. I can see a lot of red shading, but the positive increases are hard to distinguish. 

In the leak report, I am seeing records that indicate a bug somewhere in the process. For instance. "15 v 2, you split, stood was right". In isn't possible to split a 15 in any version of blackjack, two identical cards always make the hand total even. Another example is splitting 18 (two 9s). 18 v 10 should not split, stood is right. the record is correct. 18 v 2 should split, not stand. the record is wrong. soft 19 v 6 should be a double. the record is incorrect. soft 21 v 4, you split. The record is wrong, a soft 21 is blackjack. Make sure no daily or tournament hands are included, or practice tool hands, or the npcs hands either. 

I'd like the "achievements" tab to read "Achievements & Challenges" on the main menu. We should also come up with a few more challenges, but make them easier than the existing ones.  

In the tournament mode, I am still unable to proceed to the next round. Does it have anything to do with being on autoplay?

For the counting tab in the practice tool, the count is being updated on screen, which should be hidden from the user initally. They can show the count to verify it with what they have been tracking. There are also no actual cards being dealt on the screen, so the user can't even practice tracking the count, which is the whole point of the tool. we should have the the game run automatically with 3 npcs spots playing basic strategy. There are 3 speed modes that work the same as the speed setting on the main menu, except it is separate and should not be used as the same setting as the general speed setting for the main game. 

The animations on the replay mode are better, but not perfect. Some cards are drawn with an animation on every step, not just the card currently being dealt. Sometimes it is all of the cards, and sometimes it is just the last hand, and the dealers hand. 

In the replay mode, when I repeatedly press "H", to skip a hand. On the first card dealt, "skip hand" move to the next hand, which gets dealt it's first card. On the last hand, I press "H", and get dealt 1 card. Then I press "H' again, and it jumps all the way to the dealers hand, skipping all of the players actions. 
The correct behavior should be: on a fresh round, pressing "H" the first time will skip all of the inital deal, proceeding to the point where all players have two cards, and the first player has the first action. Then if you press "H" again, you skip all of the first players hand, and then move to the next player. Each time you press "H", fast forward through their actions, and skip to the next player. 
Pressing "R" acts as expected, however, if I press "R" once to reach the end of the round, and then I press it again, I expect it to move onto the beginning of the next round, without skipping to the end of the hand. If the user the presses "R" again (the third time), it would then skip to the end of the next shoe. Pressing R and then R again should skip the current round, and then move onto the BEGINNING of the next round (kind of like how pressing "R" at the end of a normal gameplay round works.)
The analysis tab on the replay screen needs to be spaced out better. Bring the stats text down lower so the text is not overlapping. 

In general, I'd like to do a full audit of our project and look for instances where the text is overlapping with other text. Document the instance and analyze how we could change the UI layout to ensure all text is readable. We should also think about way to guard against this in the future. 

I also want to do a full audit of all the graphs we have throughout the project. Each graph should have: 
• Title: States what the graph shows, typically naming the variables or relationship being measured.
• Axes and Labels: Defines the horizontal (x-axis) and vertical (y-axis) lines with clear labels and units of measurement (such as seconds, dollars, or percentage).
• Scale and Intervals: Uses evenly spaced intervals along each axis so distances accurately represent equal changes in value.
• Plotted Data: Displays the actual values using points, bars, lines, or markers so patterns and comparisons stand out.
• Legend (Key): Explains what different colors, line styles, or markers mean when a graph plots more than one dataset or category.

After we address all the issues in the document, I want to do a full data reset to see fresh graphs and statistics summaries.






