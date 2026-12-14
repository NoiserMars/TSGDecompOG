#ifndef ASURA_DEBUGGING_H
#define ASURA_DEBUGGING_H

// Engine debug switches.
// Static debug flags for render modes: highlighted curves, graphic-novel looks, wireframe, wolf vision.
class Asura_Debugging {
public:
    static void Initialise();

    static bool HighlightCurves;
    static bool GraphicNovel;
    static bool GraphicNovel2;
    static bool Wireframe;
    static bool WolfVision;
};

#endif
