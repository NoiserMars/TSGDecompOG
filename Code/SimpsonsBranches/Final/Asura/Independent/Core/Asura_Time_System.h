#ifndef ASURA_TIME_SYSTEM_H
#define ASURA_TIME_SYSTEM_H


// Calendar date and time of day.
class Asura_Time {
public:
    Asura_Time() {}
    unsigned short m_usYear;          // 0x00
    unsigned char m_ucMonth;          // 0x02
    unsigned char m_ucDayOfMonth;     // 0x03
    unsigned char m_ucDayOfWeek;      // 0x04
    unsigned char m_ucHour;           // 0x05
    unsigned char m_ucMinute;         // 0x06
    unsigned char m_ucSecond;         // 0x07
};

// Reads the console's current date and time.
class Asura_Time_System {
public:
    static Asura_Time *GetCurrentDateAndTime();
private:
    static void Platform_GetCurrentDateAndTime();

    static Asura_Time s_xTime;
};

typedef char AsuraTimeSize[sizeof(Asura_Time) == 8 ? 1 : -1];

#endif
