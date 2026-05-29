#include <Servo.h>

const uint8_t SERPin = 4;
const uint8_t RCLKPin = 3;
const uint8_t SRCLKPin = 2;
const uint8_t SegRightEnablePin = 10;
const uint8_t SegLeftEnablePin = 11;

const uint8_t IRLosePin = 19;
const uint8_t IRRampUpPin = 20;
const uint8_t IRLoop = 21;

const uint8_t speakerPin = 39;

byte numberToDisplay[10] = {
  B11111100,
  B01100000,
  B11011010,
  B11110010,
  B01100110,
  B10110110,
  B10111110,
  B11100000,
  B11111110,
  B11110110,
};
// end 7seg proprietary stuff

// OOP approach of nonblocking code:
/*
  class NonblockingTimer{
    unsigned long lastTimeExecuted = 0;
  public:
    bool msUntilNextExecution(unsigned long waitTime){
      if(millis() - lastTimeExecuted > waitTime){
        lastTimeExecuted = millis();
        return true;
      } else {
        return false;
      }
    }
  };


  // instantiate timer variables
  NonblockingTimer someVarTimer;
  NonblockingTimer anotherVarTimer;
  // uses 3680
  // gv uses 232 dyn
*/



/*
  on startup; wait 3 seconds (intermission time; maybe have some idle animation for the 7seg display)

  go into round x
  - move downramp servo up, then down to let in ball
  - spin the motor (?) / other actuators on the playfield, white house detector on

  go to next round through ir detector in downramp area

  after y number of rounds, resets
*/


// uses 3600
// gv uses 224 dyn
// LTE: Last Time Executed; needed for nonblocking code
unsigned long LTEInitializeGame = 0;
unsigned long LTEFlashingScore = 0;
unsigned long LTETimerScore = 0;
unsigned long LTEIRLose = 0;
unsigned long LTEIRRamp = 0;
unsigned long LTEIRLoop = 0;
unsigned long LTESpeakerToneWait = 0;
unsigned long LTESpeakerOn = 0;
unsigned long LTEDisplay = 0;

unsigned long LTEDebug1 = 0;
unsigned long LTEDebug2 = 0;

const uint8_t speakerToneDelay = 5;
bool speakerEmittingFlag = false;       // for overriding

// global vars for game logic
int8_t score = -1;
int currentRound = 0;
int numRounds = 3;
bool timerActive = false;
bool IdleFlashScoreOn = false;
bool nextRoundFlag = false;
bool gameOn = false;
bool roundsOver = false;

//Interrupt debugging booleans
bool debugPZInterrupt = false;
bool debugPlayfieldActiveIRSensor = false;
bool debugLoopIRSensor = false;

Servo ballGates;
const uint8_t ballGatesPWMpin = 5;
const int ballGateDelay = 250; // adjust if needed

void setup() {
  // put your setup code here, to run once:
  Serial.begin(9600);
  pinMode(LED_BUILTIN,OUTPUT);

  // shift register pins for 7seg
  pinMode(SERPin,OUTPUT);
  pinMode(RCLKPin,OUTPUT);
  pinMode(SRCLKPin,OUTPUT);
  // writing HIGH to the bjt base turns each corresponding display
  pinMode(SegLeftEnablePin,OUTPUT);
  pinMode(SegRightEnablePin,OUTPUT);

  // Various IR input pins (interrupt compatible pins)
  pinMode(IRLosePin,INPUT_PULLUP);
  pinMode(IRRampUpPin,INPUT_PULLUP);
  pinMode(IRLoop,INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(IRLosePin), PZloseInterrupt, RISING);
  attachInterrupt(digitalPinToInterrupt(IRRampUpPin), playfieldActive, RISING);
  attachInterrupt(digitalPinToInterrupt(IRLoop), ballThroughLoop, RISING);

  pinMode(speakerPin,OUTPUT);

  ballGates.attach(ballGatesPWMpin);
  ballGates.write(0);
}

void loop() {
  // beginning of game; wait 5 seconds w idle animation (see below)
  

  /////////////////////////////// MAIN GAME LOGIC ////////////////////////////////////
  if(waitUntilNextExecution(LTEDebug1,500)){
    Serial.println("game running");
    Serial.println("current round: " + String(currentRound));
    // Serial.println("IR LOSE PIN reading: " + String(digitalRead(IRLosePin)));
    // Serial.println(speakerEmittingFlag);  
  }
  
  //initial actions of the first round
  if(currentRound == 0){
    currentRound = 1;           // activate loop
    score = 0;                  // score from -1 to 0
    timerActive = false;        // timer to increment score
    LTETimerScore = millis();   // timer score incrementer starts at the beginning of the round
    nextRoundFlag = true;
  }

  // spin motor + turn on actuators

  // IR detector white house
  if(/*IR WHITE HOUSE DETECTED*/false){
    score += 5;
  }

  // INTERRUPT: increase round counter when IR sees losing ball; RISING EDGE
  // post interrupt, move ballToPlungerServo servo
  if(nextRoundFlag){
    Serial.print("\n\nActivating plunger servo mechanism...\n\n");
    ballToPlungerServo();
    nextRoundFlag = false;
    timerActive = false;
  }
  
  // timer increasing score, one point every 5 seconds; NEED A WAY TO TURN BACK ON AFTER LOST (another ir sensor?)
  if(waitUntilNextExecution(LTETimerScore,5000) /*&& timerActive*/){
    score++;
  }

  //display score every 10ms
  if(waitUntilNextExecution(LTEDisplay,10) && gameOn) {
    intToDisplay();
  }
  /////////////////////////// END OF MAIN GAME LOGIC /////////////////////////////////


  ////////////////////////// DEBUGGING CODE ////////////////////////
  if(debugPZInterrupt) {
    Serial.print("\n\nPiazzo Sensor INTERRUPT called, round over...\n\n");
    debugPZInterrupt = false;
  }

  if(debugPlayfieldActiveIRSensor) {
    Serial.print("\n\nPlayfield IR sensor INTERRUPT called, playfield is now active...\n\n");
    debugPlayfieldActiveIRSensor = false;
  }
 
  if(debugLoopIRSensor) {
    Serial.print("\n\nLoop IR sensor INTERRUPT called, increasing score...\n\n");
    debugLoopIRSensor = false;
  }  
  ////////////////////// END OF DEBUGGING CODE /////////////////////


  if(waitUntilNextExecution(LTEDebug2,500)){
    Serial.println("idling");
    Serial.println("");
    Serial.println(speakerEmittingFlag);
  }

  speakerToneContinuous(1,50); // testing to see if theres any sound

  // turn off actuators + motors here?
  // if game isnt running, idle animations will run here:
  if(!gameOn){
    // machine just turned on, have some idle animation playing in the 7seg displays
    if(waitUntilNextExecution(LTEFlashingScore,100)){
      loopingAnimation();
    }
    gameOn = true;
  } 

  // This occurs when PZ sensor sets roundsOver flag to true.
  if(gameOn && roundsOver){
    // machine has already been played, flash the score every qtr second
    if(waitUntilNextExecution(LTEFlashingScore,250)){
      IdleFlashScoreOn = !IdleFlashScoreOn;
    }
    if(IdleFlashScoreOn){
      intToDisplay(score);
    } else {
      digitalWrite(SegRightEnablePin, LOW);
      digitalWrite(SegLeftEnablePin, LOW);
    }
  }

}

/* 
Returns `true` when waitTime amount of milliseconds has passed.
Each conditional this is embedded in needs its own corresponding "lastTimeExecuted" variable
*/
bool waitUntilNextExecution(unsigned long &lastTimeExecuted, unsigned long waitTime){
  if(millis() - lastTimeExecuted > waitTime){
    lastTimeExecuted = millis();
    return true;
  } else {
    return false;
  }
}

// IR sensor interrupt functions
void PZloseInterrupt(){
  if(waitUntilNextExecution(LTEIRLose,1000) && currentRound > 0){
    currentRound++;
    timerActive = false;
    if(currentRound > numRounds){
      roundOver = true;
      //currentRound = 0;
      LTEInitializeGame = millis();
    }
    debugPZInterrupt = true;
    nextRoundFlag = true;
  }
}

/**
 * Once plunger shoots pinball, IR sensor sees ball and calls interrupt.
 * Interrupt turns on timerActive flag which allows for points to accumulate
 * while the game is on going.
 */
void playfieldActive(){
  if(waitUntilNextExecution(LTEIRRamp,1000) && currentRound > 0){
    timerActive = true;
  }
  debugPlayfieldActiveIRSensor = true;
}

void ballThroughLoop(){
  if(waitUntilNextExecution(LTEIRLoop,1000) && currentRound > 0){
    score += 5;
  }
  debugLoopIRSensor = true;
}

// blocking code allowing ball to plunger
void ballToPlungerServo(){
  ballGates.write(40);
  delay(ballGateDelay);
  ballGates.write(0);
}

//
void speakerToneContinuous(uint8_t tone,int toneDuration){
  static bool speakerOn = false;
  if(waitUntilNextExecution(LTESpeakerToneWait,tone) && speakerEmittingFlag){
    if(speakerOn){
      digitalWrite(speakerPin,speakerOn);
      speakerOn = false;
    } else {
      digitalWrite(speakerPin,speakerOn);
      speakerOn = true;
    }
  }

  if(waitUntilNextExecution(LTESpeakerOn,toneDuration)){
    speakerEmittingFlag = !speakerEmittingFlag;
  }
}

void speakerToneDiscrete(uint8_t tone, int toneDuration, uint8_t pulses){

}

//display functions
void outputDisplay(uint8_t binaryInput){
  // Outputs A-H from left to right according to binary input
  digitalWrite(RCLKPin,LOW);
  shiftOut(SERPin,SRCLKPin,LSBFIRST,binaryInput);
  digitalWrite(RCLKPin,HIGH);
}

/**
 * Display score in a non blocking manner using a hardware timer
 */
void intToDisplay() {
  if(rightOn) {
    //if rightOn is on then turn off and turn on left
    digitalWrite(SegRightEnablePin,LOW); 
    outputDisplay(numberToDisplay[(static_cast<int>(score) / 10) % 10]);
    digitalWrite(SegLeftEnablePin,HIGH);
    rightOn = false;
  }else {
    //if rightOn is off then turn off left and then turn on right
    digitalWrite(SegLeftEnablePin,LOW);
    outputDisplay(numberToDisplay[static_cast<int>(score) % 10]);
    digitalWrite(SegRightEnablePin,HIGH);
    rightOn = true;
  }
}

void loopingAnimation(){
  static uint8_t outDisplay = B10000000;
  digitalWrite(SegRightEnablePin,HIGH);
  digitalWrite(SegLeftEnablePin,HIGH);
  if(outDisplay != B00000100){
    outDisplay = outDisplay >> 1;
  } else {
    outDisplay = B10000000;
  }
  outputDisplay(outDisplay);
}