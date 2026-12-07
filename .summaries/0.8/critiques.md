This is a list of changes I'd like to make, or bugs I found during testing. Here is the list, you can choose the order. I am testing the gameplay in the daily challenge mode.

Move the player name and bankroll text down by ~20 pixels. I want to move the end of round summary text that fades away to above the player name, instead of below. 
Move the daily challenge text on the felt to the bottom middle, just above the controls text. 
Move the hand total for the players below their player name, instead of above it. We also need to add a little more length to the bottom of the grey hand total background. 
Move the side bet pay table over to the bottom right corner of the felt, stacked in list order. 
For the side bet wager, the raise/lower increment should be by 1 instead of 10. If you hold it, it will increase quickly. The maximum is 100. The minimum is 1.
Move the side bet text to the side, and make the text left aligned, with 3 rows. Name, Bet, and result. 
I encounted a bug where as the player I split face cards. My first hand got an ace, and instead of forcing me to stand, and moving onto the next hand, I was able to hit. I should not be able to hit because the hand total is 21. It is techincally a soft 21 because of the ace, but you cannot hit or double, and it is not a natural blackjack so it doesn't pay 3:2. It is just a 21, and should be an automatic stand in that context. 

If a player tries to bet more chips than they have, it should automatically clamp to their bankroll (all in). We should add the "all in" text in red by their bankroll.
If a player is all in on a hand, (bankroll == 0), they cannot double or split. I encountered a bug during testing where I doubled while all in, and I won, earning me money on the double down bet that I should not have been able to place. 

I encountered another bug during testing where the dealer had a 2 showing. I had 15, I hit and got a 3 for a total of 18. The dealer flips their bottom card and it was an 8, now they have a total of 10. The dealer hit and got an Ace, 21. But the dealer kept hitting, and they drew a 3 (14) and a 10 (24). On another hand, the dealer had a 9 showing, with an ace under. That is a soft 20, and the dealer should stay. But the daler hit and got a 9, hard 19 and stood. They should not have taken the first hit. 

On the review history screen, I'm unable to click on a shoe and view the history. The text in the top right is rapidly being redrawn, so maybe that is a clue. 



For the counting practice tool, the "border asking" text should be removed. Also we need to allow the user to input the "-" sign for the negative count. 
When the user enters their number, it should be displayed in the result box. 
Move the controls and explaination below the asking box.
Hide the basic strategy response buttons if the NPC prompt is turned off.
Change the npc prompt background box to be larger in dimension, it doesn't cover the full text. 
Pressing C doesn't actually show the count.
The gameplay speed has no effect. The players hit instantaneously and you cannot count naturally. We want the npcs to take their actions with a pause in between to simulate the natural flow of the game, and then they can speed it up with the speed setting. 

For the basic strategy tool, I was previously able to click on the response buttons, but now I can't submit an answer. I should also be able to answer by pressing the related key button on my keyboard, but that isn't working either. 

On the custom game rules screen, the up/down keys move too quickly. It jumps to the first or last item in the list, instead of cycling one by one. 


Something is off with the graph on the simulation lab screen. I ran a simualtion with basicstrategy no count and a 1000 bankroll. I ran 1000, and 10000 hands, and the bankroll was +1225, which is more than double the inital bankroll. That is ridiculous and is not realistic. The bankroll should be within the range of the edge on blackjack, which is +- ~2%. I don't want to force the variance into that window, but the current behavior is clearly wrong. 

In tournament mode, the npc hit a soft 18 against a dealers 3, that seems like a bug. This could indicate there is something wrong with how aces are interpreted. IT would be a double down, but this action was after an inital hit, so doubling was not allowed. If the double action failed and fell through to a hit, that could make sense, but it is still incorrect behavior. On a soft 18, if the dealer has a 2-6, you should double, if you cannot double, then stay. If the dealer has a 7 or 8, then stay. If the dealer has a 9, 10, or ace, then you should hit. 


If a player presses escape while in the middle of a game, it should open a pause menu like in the regular mode. Pressing escape should always prompt a pause menu when the user is in an activity. If they're on the main menu, or in a sub menu, escape should close the menu and go back a step. 
If the user presses escape on the main menu, it should open a menu asking "Quit Game?" with options for "yes" or "no". IF the user hits enter on the pop up, it closes the game. If they hit escape again, it closes the quit game menu. 