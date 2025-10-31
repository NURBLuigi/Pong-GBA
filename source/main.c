#include <stdio.h>
#include <tonc.h>
#include <tonc_text.h>
#include <stdlib.h>

//---------------------------------------------------------------------------------
// Program entry point
//---------------------------------------------------------------------------------
// In text.c
TXT_BASE __txt_base;
TXT_BASE *gptxt= &__txt_base;

//Helper constants
const char scores[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'};
static unsigned int const PowersOf10[] =
    {1, 10, 100, 1000, 10000, 100000,
     1000000, 10000000, 100000000, 1000000000};

typedef struct paddle {
    int x;
    int y;
    int xPrev;
    int yPrev;
    int width;
    int height;
    int velocityX;
    int velocityY;
}paddle;

//Ensure a consistent framerate
void vid_sync() {
    while(REG_VCOUNT >= 160);
    while(REG_VCOUNT < 160);
}

void wait(int seconds)
{
    int frames = seconds*60;
    do {
        vid_sync();
    }while(frames--);
}

//Draw player paddle
void drawPaddle(paddle* area) {
    for(int i = area->x; i < area->x+ area->width; i++)
        for(int j = area->y; j < area->y + area->height; j++)
            m3_plot(i, j, CLR_WHITE);
}

//Clear space for next frame
void clearArea(paddle* area) {
    for(int i = area->xPrev; i < area->xPrev+ area->width; i++)
        for(int j = area->yPrev; j < area->yPrev + area->height; j++)
                m3_plot(i, j, CLR_BLACK);
}

//Check if paddles are touching
bool isTouching(paddle p1, paddle p2) {
    if(p1.x < p2.x)
        return ((p1.x+p1.width) >= p2.x) && (((p1.y+p1.height) >= p2.y) && (p1.y <= (p2.y+p2.height)));
    if(p1.x > p2.x)
        return (p1.x <= (p2.x+p2.width)) && (((p1.y+p1.height) >= p2.y) && (p1.y <= (p2.y+p2.height)));
}

//Fix integer values
int capInt(int n, int min, int max) {
    return (n < min) ? min : (n > max) ? max : n;
}

//Erase what's on screen
void clearScreen() {
    for(int i = 0; i < SCREEN_WIDTH; i++)
        for(int j = 0; j < SCREEN_HEIGHT; j++)
            m3_plot(i, j, CLR_BLACK);
}

int log2(int n) {
    int result = 0;
    while(n >>= 1) result++;

    return result;
}

int log10(int n) {
    //Make exception for 0
    if (n == 0)
        return 0;

    int t, r;
    int term = log2(n);

    t = (term + 1) * 1233 >> 12; // Approximate log10 using log2(n)/log2(10)
    r = t - (n < PowersOf10[t]); // Correct by comparing to lookup table
    return r;
}

//Convert integer to string
char* itoS(int num) {
    int digits = log10(num)+1;
    char* s = (char*)malloc(sizeof(char)*digits);

    for(int i = 0; i < digits; i++) {
        s[digits-i-1] = scores[num%10];
        num /= 10;
    }

    return s;
}

paddle playerP, computerP, ball;
void initGame(){
    //Player---------------------
    playerP.x = 1;
    playerP.y = 60;
    playerP.xPrev = playerP.x;
    playerP.yPrev = playerP.y;
    playerP.width = 8;
    playerP.height = 24;
    playerP.velocityX = 0;
    playerP.velocityY = 0;

    //Computer--------------------
    computerP.x = 231;
    computerP.y = 60;
    computerP.xPrev = computerP.x;
    computerP.yPrev = computerP.y;
    computerP.width = 8;
    computerP.height = 24;
    computerP.velocityX = 0;
    computerP.velocityY = 0;

    //Ball------------------------
    ball.x = SCREEN_WIDTH/2 - 4;
    ball.y = SCREEN_HEIGHT/2 - 4;
    ball.xPrev = ball.x;
    ball.yPrev = ball.y;
    ball.width = 8;
    ball.height = 8;
    ball.velocityY = 0;
    ball.velocityX = 2;

    /*Draw to screen--------------
    drawPaddle(&playerP);
    drawPaddle(&computerP);
    for(unsigned short i = 0; i < SCREEN_HEIGHT; i++)
        m3_plot(SCREEN_WIDTH/2, i, CLR_WHITE); */
}

int main(void) {
    //Set mode 3 with BG 2 and initialize text system
	REG_DISPCNT = DCNT_MODE3 | DCNT_BG2;
    txt_init_std();

    //Initialize game variables
    int frame = 0;
    int p1Score = 0;
    int p2Score = 0;
    int gameState = 0;
    int gameMode = 0;
    initGame();

    //Game loop----------------------
    while(1) {
        vid_sync(); //Wait for VBLANK

        switch(gameState) {
            //Title screen
            case 0:
                m3_puts(108, 12, "PONG", CLR_WHITE);
                m3_puts(84, 50, "Select mode:", CLR_WHITE);
                m3_puts(84, 64, "VS Player 2", CLR_WHITE);
                m3_puts(84, 72, "VS Computer", CLR_WHITE);
                if(gameMode == 0) {
                    m3_puts(64, 64, "->", CLR_WHITE);
                    m3_puts(64, 72, "->", CLR_BLACK);
                }
                if(gameMode == 1) {
                    m3_puts(64, 64, "->", CLR_BLACK);
                    m3_puts(64, 72, "->", CLR_WHITE);
                }

                if(KEY_DOWN_NOW(KEY_UP))
                    gameMode = 0;
                if(KEY_DOWN_NOW(KEY_DOWN))
                    gameMode = 1;
                if(KEY_DOWN_NOW(KEY_START)) {
                    gameState = 1;
                    clearScreen();
                }

                break;
            //Score screen
            case 1:
                clearArea(&ball);
                m3_puts(32, 8, itoS(p1Score), CLR_WHITE); //Display player 1 score
                m3_puts(SCREEN_WIDTH-32, 8, itoS(p2Score), CLR_WHITE); //Display player 2 score
                wait(1);
                gameState = 2;
                clearScreen();
                break;

            //Gameplay screen
            case 2:
                //Check keys pressed -- player 1
                if(!(KEY_DOWN_NOW(KEY_UP) != KEY_DOWN_NOW(KEY_DOWN))) {
                    if(!(frame&3))
                        playerP.velocityY += (playerP.velocityY < 0) ? 1 : (playerP.velocityY > 0) ? -1 : 0;
                }
                else {
                    if(KEY_DOWN_NOW(KEY_UP))
                        playerP.velocityY = -2;
                    if(KEY_DOWN_NOW(KEY_DOWN))
                        playerP.velocityY = 2;
                }

                //If playing against computer check ball movement
                if(gameMode == 1) {
                    if(ball.velocityX > 0 && ball.y >= computerP.y+6) {
                        computerP.velocityY = 3;
                    }
                    else if(ball.velocityX > 0 && ball.y <= computerP.y) {
                        computerP.velocityY = -3;
                    }
                    else {
                        if(!(frame&3))
                            computerP.velocityY += (computerP.velocityY < 0) ? 1 : (computerP.velocityY > 0) ? -1 : 0;
                    }
                }
                else {
                    if(!(KEY_DOWN_NOW(KEY_A) != KEY_DOWN_NOW(KEY_B))) {
                        if(!(frame&3))
                            computerP.velocityY += (computerP.velocityY < 0) ? 1 : (computerP.velocityY > 0) ? -1 : 0;
                    }
                    else {
                        if (KEY_DOWN_NOW(KEY_A))
                            computerP.velocityY = -2;
                        if(KEY_DOWN_NOW(KEY_B))
                            computerP.velocityY = 2;
                    }
                }

                //Check if ball is touching paddle
                if(isTouching(ball, playerP) || isTouching(ball, computerP)) {
                    ball.velocityX *= -1;
                    int offset;
                    if(ball.velocityX > 0) {
                        ball.velocityY += playerP.velocityY;
                        offset = ball.y - playerP.y;
                        if (offset < 0)
                            ball.velocityY -= 1;
                        else if (offset > (playerP.height-ball.height))
                            ball.velocityY += 1;
                    }
                    else {
                        ball.velocityY += computerP.velocityY;
                        offset = ball.y - computerP.y;
                        if (offset < 0)
                            ball.velocityY -= 1;
                        else if (offset > (playerP.height-ball.height))
                            ball.velocityY += 1;
                    }
                }

                //Touches screen edges - top/bottom
                if(ball.y <= 0 || ball.y+ball.height >= SCREEN_HEIGHT)
                    ball.velocityY *= -1;

                //Touches screen edges - left/right
                if(ball.x == 0 || ball.x+ball.width == SCREEN_WIDTH) {
                    if(ball.x == 0)
                        p2Score++;
                    else
                        p1Score++;
                    ball.x = SCREEN_WIDTH/2 - 4;
                    ball.y = SCREEN_HEIGHT/2 - 4;
                    ball.velocityX *= -1;
                    ball.velocityY = 0;

                    if((p1Score >= 11 || p2Score >= 11) && ABS(p1Score-p2Score) >= 2)
                        gameState = 3;
                    else
                        gameState = 1;
                }

                //Update screen positions
                playerP.y += playerP.velocityY;
                playerP.y = capInt(playerP.y, 0, (SCREEN_HEIGHT-(playerP.height-1)));
                computerP.y += computerP.velocityY;
                computerP.y = capInt(computerP.y, 0, (SCREEN_HEIGHT-(computerP.height-1)));
                ball.x += ball.velocityX;
                ball.y += ball.velocityY;

                //Clear last frame
                clearArea(&playerP);
                clearArea(&computerP);
                clearArea(&ball);

                drawPaddle(&ball); //Update ball's position
                break;

            //Win Screen
            case 3:
                clearScreen();
                if(p1Score > p2Score)
                    m3_puts(65, SCREEN_HEIGHT/2, "PLAYER 1 WINS!", CLR_WHITE);
                else if(gameMode == 0)
                    m3_puts(65, SCREEN_HEIGHT/2, "PLAYER 2 WINS!", CLR_WHITE);
                else if(gameMode == 1)
                    m3_puts(78, SCREEN_HEIGHT/2, "COMPUTER WINS!", CLR_WHITE);
                m3_puts(50, SCREEN_HEIGHT/2+8, "Press A to restart", CLR_WHITE);
                gameState = 4;
                break;

            case 4:
                if(KEY_DOWN_NOW(KEY_A)) {
                    p1Score = p2Score = 0;
                    frame = 0;
                    initGame();
                    gameState = 0;
                    clearScreen();
                }
                break;

            default:
                break;
        }

        if(gameState == 1 || gameState == 2) {
            //Draw to screen
            drawPaddle(&playerP);
            drawPaddle(&computerP);
            for(unsigned short i = 0; i < SCREEN_HEIGHT; i++)
                m3_plot(SCREEN_WIDTH/2, i, CLR_WHITE);

            //Update previous positions
            playerP.xPrev = playerP.x;
            playerP.yPrev = playerP.y;
            computerP.xPrev = computerP.x;
            computerP.yPrev = computerP.y;
            ball.xPrev = ball.x;
            ball.yPrev = ball.y;
            frame++;
        }
    }

    return 0;
}
