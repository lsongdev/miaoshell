#include "Buzzer.h"
#include <BoardConfig.h>
namespace hal { namespace buzzer {
void begin() { ledcSetup(0, 2000, 8); ledcAttachPin(board::buzzer, 0); stop(); }
void play(int frequency) { ledcWriteTone(0, frequency); }
void stop() { ledcWriteTone(0, 0); }
}}
