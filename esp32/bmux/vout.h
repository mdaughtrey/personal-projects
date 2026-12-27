#ifndef VOUT_H
#define VOUT_H

class Vout
{
public:
    inline static bool enabled = true;
    inline static void toggle() { enabled = !enabled; }
    inline static void set(bool set) { enabled = set; }
    Vout() {}
    void operator() (const char * fmt, ...)
    {
        if (!enabled) return;
        char buffer[256];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buffer, 255, fmt, args);
        va_end(args);
        Serial.print(buffer);
    }
};

extern Vout vout;

#endif // VOUT_H
