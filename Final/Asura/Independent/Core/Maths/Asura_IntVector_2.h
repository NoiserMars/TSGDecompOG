#ifndef ASURA_INTVECTOR_2_H
#define ASURA_INTVECTOR_2_H

// Two-component int vector; iX / iY or as an array.
class Asura_IntVector_2 {
public:
    Asura_IntVector_2() {}
    Asura_IntVector_2(int iNewX, int iNewY)
    {
        iX = iNewX;
        iY = iNewY;
    }
    union {
        struct {
            int iX;
            int iY;
        };
        int iElement[2];
    };
};
typedef char AsuraIntVector2Size[sizeof(Asura_IntVector_2) == 8 ? 1 : -1];

#endif
