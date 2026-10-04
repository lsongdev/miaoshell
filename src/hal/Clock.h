#pragma once
namespace hal { namespace clock {
void begin();
void update();
bool format(char *text); // Six-byte buffer; HH:MM, or --:-- until synchronized.
}}
