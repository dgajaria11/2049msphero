/************** ECE2049 Lab 2 -- MSP430 Hero ****************/
/**************         22 Apr 2026          ****************/
/***********************************************************/

#include <msp430.h>
#include "peripherals.h"

// Function Prototypes
void swDelay(char numLoops);

// Note pitch period values (ACLK = 32768 Hz; ticks = 32768 / freq_Hz)
#define PITCH_G    42    // G4  784 Hz
#define PITCH_Bb   70    // Bb4 466 Hz
#define PITCH_C    63    // C5  523 Hz
#define PITCH_Cs   59    // C#5 554 Hz
#define PITCH_D    56    // D5  587 Hz
#define PITCH_E    50    // E5  659 Hz
#define PITCH_F    47    // F5  698 Hz
#define PITCH_A    74    // A4  440 Hz

// LED masks (setLeds bitmask -> corresponds to button number)
// 0x08=Red(S1=1), 0x04=Green(S2=2), 0x02=Blue(S3=3), 0x01=Yellow(S4=4)
#define LED_RED    0x08
#define LED_GREEN  0x04
#define LED_BLUE   0x02
#define LED_YELLOW 0x01
#define ALL_LEDS   0x0F

typedef struct {
    unsigned int  pitch;     // ACLK period ticks
    unsigned int  duration;  // timer counts at 5ms each
    unsigned char led;       // setLeds() bitmask
} Note;

#define SONG_LENGTH 28

const Note song[SONG_LENGTH] = {
    // Intro (uses A, E, D, F to satisfy 8-pitch requirement)
    {PITCH_A,  120, LED_BLUE},
    {PITCH_E,  120, LED_GREEN},
    {PITCH_D,  120, LED_RED},
    {PITCH_F,  160, LED_YELLOW},
    // Smoke on the Water riff x2 (uses G, Bb, C, C#)
    {PITCH_G,  160, LED_RED},
    {PITCH_Bb, 160, LED_GREEN},
    {PITCH_C,  200, LED_BLUE},
    {PITCH_G,  160, LED_RED},
    {PITCH_Bb, 160, LED_GREEN},
    {PITCH_Cs, 100, LED_YELLOW},
    {PITCH_C,  200, LED_BLUE},
    {PITCH_G,  160, LED_RED},
    {PITCH_Bb, 160, LED_GREEN},
    {PITCH_C,  160, LED_BLUE},
    {PITCH_Bb, 160, LED_GREEN},
    {PITCH_G,  200, LED_RED},
    {PITCH_G,  160, LED_RED},
    {PITCH_Bb, 160, LED_GREEN},
    {PITCH_C,  200, LED_BLUE},
    {PITCH_G,  160, LED_RED},
    {PITCH_Bb, 160, LED_GREEN},
    {PITCH_Cs, 100, LED_YELLOW},
    {PITCH_C,  200, LED_BLUE},
    {PITCH_G,  160, LED_RED},
    {PITCH_Bb, 160, LED_GREEN},
    {PITCH_C,  160, LED_BLUE},
    {PITCH_Bb, 160, LED_GREEN},
    {PITCH_G,  200, LED_RED},
};

// Game state
static int state = 0;

// Game globals
static unsigned int  noteIndex    = 0;
static unsigned int  score        = 0;
static unsigned int  missCount    = 0;
static unsigned int  noteStartTime = 0;
static unsigned char noteHit      = 0;
static unsigned char noteActive   = 0;

// Main
void main(void)
{
    unsigned char currKey = 0;

    WDTCTL = WDTPW | WDTHOLD;

    initLeds();
    configDisplay();
    configKeypad();
    initButtons();
    configTimerA2();
    __bis_SR_register(GIE);

    Graphics_clearDisplay(&g_sContext);
    Graphics_Rectangle box = {.xMin = 5, .xMax = 91, .yMin = 5, .yMax = 91};
    Graphics_drawRectangle(&g_sContext, &box);
    Graphics_flushBuffer(&g_sContext);

    while (1)
    {
        switch (state)
        {
        /* ---- WELCOME ---- */
        case 0:
        {
            unsigned int countStart;
            int i;
            char countStr[4] = {' ', '3', ' ', '\0'};

            Graphics_clearDisplay(&g_sContext);
            Graphics_drawStringCentered(&g_sContext, "MSP430 Hero", AUTO_STRING_LENGTH, 48, 25, TRANSPARENT_TEXT);
            Graphics_drawStringCentered(&g_sContext, "Press *",     AUTO_STRING_LENGTH, 48, 50, TRANSPARENT_TEXT);
            Graphics_drawStringCentered(&g_sContext, "to start",    AUTO_STRING_LENGTH, 48, 60, TRANSPARENT_TEXT);
            Graphics_flushBuffer(&g_sContext);

            // Wait for '*'
            currKey = 0;
            while (currKey != '*')
                currKey = getKey();

            // Reset game variables
            noteIndex = 0; score = 0; missCount = 0;
            noteActive = 0; noteHit = 0;

            // Countdown using timerCount (Timer A2, 5ms ticks, 200 = 1 sec)
            for (i = 3; i >= 0; i--) {
                Graphics_clearDisplay(&g_sContext);
                if (i > 0) {
                    countStr[1] = '0' + i;
                    Graphics_drawStringCentered(&g_sContext, countStr, 3, 48, 44, TRANSPARENT_TEXT);
                    if      (i == 3) setLeds(LED_RED);
                    else if (i == 2) setLeds(LED_GREEN);
                    else             setLeds(LED_BLUE);
                } else {
                    Graphics_drawStringCentered(&g_sContext, "GO!", AUTO_STRING_LENGTH, 48, 44, TRANSPARENT_TEXT);
                    setLeds(LED_RED | LED_GREEN | LED_BLUE);
                }
                Graphics_flushBuffer(&g_sContext);
                countStart = timerCount;
                while ((unsigned int)(timerCount - countStart) < 200); // wait 1 sec
            }
            setLeds(0);
            Graphics_clearDisplay(&g_sContext);
            Graphics_flushBuffer(&g_sContext);
            state = 1;
            break;
        }

        /* ---- PLAYING ---- */
        case 1:
        {
            unsigned char btn;
            unsigned char expectedBtn;
            unsigned char scoreStr[12];
            unsigned char missStr[11];

            if (!noteActive) {
                // Start next note
                BuzzerOnPitch(song[noteIndex].pitch);
                setLeds(song[noteIndex].led);
                noteStartTime = timerCount;
                noteHit = 0;
                noteActive = 1;

                // Update LCD
                Graphics_clearDisplay(&g_sContext);
                Graphics_drawStringCentered(&g_sContext, "MSP430 Hero", AUTO_STRING_LENGTH, 48, 5, TRANSPARENT_TEXT);

                scoreStr[0]='S'; scoreStr[1]='c'; scoreStr[2]='o'; scoreStr[3]='r';
                scoreStr[4]='e'; scoreStr[5]=':';
                scoreStr[6] = '0' + (unsigned char)(score / 10);
                scoreStr[7] = '0' + (unsigned char)(score % 10);
                scoreStr[8] = '/'; scoreStr[9]='2'; scoreStr[10]='8'; scoreStr[11]='\0';
                Graphics_drawStringCentered(&g_sContext, scoreStr, AUTO_STRING_LENGTH, 48, 40, TRANSPARENT_TEXT);

                missStr[0]='M'; missStr[1]='i'; missStr[2]='s'; missStr[3]='s';
                missStr[4]='e'; missStr[5]='s'; missStr[6]=':';
                missStr[7] = '0' + (unsigned char)missCount;
                missStr[8] = '/'; missStr[9]='3'; missStr[10]='\0';
                Graphics_drawStringCentered(&g_sContext, missStr, AUTO_STRING_LENGTH, 48, 55, TRANSPARENT_TEXT);

                Graphics_flushBuffer(&g_sContext);
            }

            btn = getButton();

            // Both LaunchPad buttons = reset to welcome
            if (btn == 5) {
                BuzzerOff(); setLeds(0);
                noteIndex=0; score=0; missCount=0; noteActive=0;
                state = 0;
                break;
            }

            // Map LED to expected button
            switch (song[noteIndex].led) {
                case LED_RED:    expectedBtn = 1; break;
                case LED_GREEN:  expectedBtn = 2; break;
                case LED_BLUE:   expectedBtn = 3; break;
                default:         expectedBtn = 4; break;
            }

            // First button press within note window counts
            if (btn >= 1 && btn <= 4 && !noteHit) {
                noteHit = 1;
                if (btn == expectedBtn)
                    score++;
                else
                    missCount++;
            }

            // Advance note when duration elapsed
            if ((unsigned int)(timerCount - noteStartTime) >= song[noteIndex].duration) {
                BuzzerOff();
                setLeds(0);
                if (!noteHit) missCount++;
                noteIndex++;
                noteActive = 0;

                if (missCount >= 3)
                    state = 3;
                else if (noteIndex >= SONG_LENGTH)
                    state = 2;
            }
            break;
        }

        /* ---- WIN ---- */
        case 2:
        {
            unsigned char winStr[6];
            Graphics_clearDisplay(&g_sContext);
            Graphics_drawStringCentered(&g_sContext, "YOU WIN!", AUTO_STRING_LENGTH, 48, 15, TRANSPARENT_TEXT);
            Graphics_drawStringCentered(&g_sContext, "Score:",   AUTO_STRING_LENGTH, 48, 35, TRANSPARENT_TEXT);
            winStr[0] = '0' + (unsigned char)(score / 10);
            winStr[1] = '0' + (unsigned char)(score % 10);
            winStr[2] = '/'; winStr[3]='2'; winStr[4]='8'; winStr[5]='\0';
            Graphics_drawStringCentered(&g_sContext, winStr,     AUTO_STRING_LENGTH, 48, 45, TRANSPARENT_TEXT);
            Graphics_drawStringCentered(&g_sContext, "Press #",  AUTO_STRING_LENGTH, 48, 65, TRANSPARENT_TEXT);
            Graphics_flushBuffer(&g_sContext);

            // Celebration flash
            setLeds(ALL_LEDS); BuzzerOnPitch(PITCH_E); swDelay(3);
            setLeds(0);        BuzzerOff();             swDelay(2);
            setLeds(ALL_LEDS); BuzzerOnPitch(PITCH_G); swDelay(3);
            setLeds(0);        BuzzerOff();

            currKey = 0;
            while (currKey != '#')
                currKey = getKey();

            Graphics_clearDisplay(&g_sContext);
            state = 0;
            break;
        }

        /* ---- LOSE ---- */
        case 3:
        {
            unsigned char loseStr[6];
            Graphics_clearDisplay(&g_sContext);
            Graphics_drawStringCentered(&g_sContext, "YOU LOSE!", AUTO_STRING_LENGTH, 48, 15, TRANSPARENT_TEXT);
            Graphics_drawStringCentered(&g_sContext, "Score:",    AUTO_STRING_LENGTH, 48, 35, TRANSPARENT_TEXT);
            loseStr[0] = '0' + (unsigned char)(score / 10);
            loseStr[1] = '0' + (unsigned char)(score % 10);
            loseStr[2] = '/'; loseStr[3]='2'; loseStr[4]='8'; loseStr[5]='\0';
            Graphics_drawStringCentered(&g_sContext, loseStr,    AUTO_STRING_LENGTH, 48, 45, TRANSPARENT_TEXT);
            Graphics_drawStringCentered(&g_sContext, "Press #",  AUTO_STRING_LENGTH, 48, 65, TRANSPARENT_TEXT);
            Graphics_flushBuffer(&g_sContext);

            // Humiliation flash
            setLeds(ALL_LEDS); BuzzerOnPitch(200); swDelay(3);
            setLeds(0);        BuzzerOff();         swDelay(2);
            setLeds(ALL_LEDS); BuzzerOnPitch(200); swDelay(3);
            setLeds(0);        BuzzerOff();

            currKey = 0;
            while (currKey != '#')
                currKey = getKey();

            Graphics_clearDisplay(&g_sContext);
            state = 0;
            break;
        }

        } // end switch
    } // end while (1)
}


void swDelay(char numLoops)
{
    volatile unsigned int i, j;
    for (j = 0; j < numLoops; j++)
    {
        i = 50000;
        while (i > 0)
            i--;
    }
}
