#ifndef ASURA_PROGRESSBAR_H
#define ASURA_PROGRESSBAR_H

// Progress display drawn by a loading screen while files load.

// Update takes the new progress and returns whether it wants drawing; Render draws it.
class Asura_ProgressDisplay {
public:
    virtual ~Asura_ProgressDisplay();
    virtual void Render() = 0;
    virtual bool Update(float fProgress);
    virtual void Reset();
    float GetProgress() const { return m_fProgress; }

private:
    float m_fProgress;
};

#endif
