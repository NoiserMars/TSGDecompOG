#include "Asura_Mem.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_GX.h"
#include "RVL_WPAD.h"
#include "Asura_CommandConsole.h"
#include "Asura_Wii_Input.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

inline Asura_Wii_Controller::Asura_Wii_Controller(unsigned uControllerIndex)
    : Asura_Controller(uControllerIndex, 52),
      m_xRemoteIndividualFlickSpikeDetection(Asura_Maths::ZeroVector3),
      m_xNunchuckIndividualFlickSpikeDetection(Asura_Maths::ZeroVector3),
      m_xRemoteFlickSpikeDetection(Asura_Maths::ZeroVector3),
      m_xNunchuckFlickSpikeDetection(Asura_Maths::ZeroVector3),
      m_xRemoteInOutSpikeDetection(Asura_Maths::ZeroVector3),
      m_xNunchuckInOutSpikeDetection(Asura_Maths::ZeroVector3),
      m_xRemoteUpDownSpikeDetection(Asura_Maths::ZeroVector3),
      m_xNunchuckUpDownSpikeDetection(Asura_Maths::ZeroVector3),
      m_xRemoteLeftRightSpikeDetection(Asura_Maths::ZeroVector3),
      m_xNunchuckLeftRightSpikeDetection(Asura_Maths::ZeroVector3),
      m_xRemoteClockwiseCircleSpikeDetection(Asura_Maths::ZeroVector3),
      m_xRemoteAntiClockwiseCircleSpikeDetection(Asura_Maths::ZeroVector3),
      m_xNunchuckClockwiseCircleSpikeDetection(Asura_Maths::ZeroVector3),
      m_xNunchuckAntiClockwiseCircleSpikeDetection(Asura_Maths::ZeroVector3),
      m_uCurrentSample(0),
      m_uNumberOfRemoteSpikes(0),
      m_uNumberOfNunchuckSpikes(0),
      m_uCurrentRemoteInOutSpike(0),
      m_uNumRemoteInOutSpikes(0),
      m_uCurrentNunchuckInOutSpike(0),
      m_uNumNunchuckInOutSpikes(0),
      m_uCurrentRemoteUpDownSpike(0),
      m_uNumRemoteUpDownSpikes(0),
      m_uCurrentNunchuckUpDownSpike(0),
      m_uNumNunchuckUpDownSpikes(0),
      m_uCurrentRemoteLeftRightSpike(0),
      m_uNumRemoteLeftRightSpikes(0),
      m_uCurrentNunchuckLeftRightSpike(0),
      m_uNumNunchuckLeftRightSpikes(0),
      m_uCurrentRemoteClockwiseCircleSpike(0),
      m_uNumRemoteClockwiseCircleSpikes(0),
      m_uCurrentRemoteAntiClockwiseCircleSpike(0),
      m_uNumRemoteAntiClockwiseCircleSpikes(0),
      m_uCurrentNunchuckClockwiseCircleSpike(0),
      m_uNumNunchuckClockwiseCircleSpikes(0),
      m_uCurrentNunchuckAntiClockwiseCircleSpike(0),
      m_uNumNunchuckAntiClockwiseCircleSpikes(0),
      m_fRemoteShakeTimer(0.0f),
      m_fNunchuckShakeTimer(0.0f),
      m_fToggleTimer(0.0f),
      m_fLastRemoteInOutSpikeTime(0.0f),
      m_fLastNunchuckInOutSpikeTime(0.0f),
      m_fLastRemoteUpDownSpikeTime(0.0f),
      m_fLastNunchuckUpDownSpikeTime(0.0f),
      m_fLastRemoteLeftRightSpikeTime(0.0f),
      m_fLastNunchuckLeftRightSpikeTime(0.0f),
      m_fLastRemoteClockwiseCircleSpikeTime(0.0f),
      m_fLastRemoteAntiClockwiseCircleSpikeTime(0.0f),
      m_fLastNunchuckClockwiseCircleSpikeTime(0.0f),
      m_fLastNunchuckAntiClockwiseCircleSpikeTime(0.0f),
      m_xCursorPosition(Asura_Maths::ZeroVector2),
      m_uControllerFlags(0)
{
    memset(m_axKpadStatus, 0, sizeof(m_axKpadStatus));
    for (unsigned u = 0; u < 4; ++u)
        m_axRemoteAccSamples[u].x = m_axRemoteAccSamples[u].y = m_axRemoteAccSamples[u].z =
            m_axNunchuckAccSamples[u].x = m_axNunchuckAccSamples[u].y = m_axNunchuckAccSamples[u].z = 0.0f;
}

// Wii input layer: controller start-up / shutdown, disconnecting Remotes past the allowed count, the connected
// controller count, and the WPAD allocator hooks (MEM2).
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

enum ASURA_WII_SPIKES {
    ASURA_WII_SPIKE_X_POS, ASURA_WII_SPIKE_X_NEG, ASURA_WII_SPIKE_Y_POS, ASURA_WII_SPIKE_Y_NEG,
    ASURA_WII_SPIKE_Z_POS, ASURA_WII_SPIKE_Z_NEG, ASURA_WII_NUM_SPIKES
};
static float dbg_fRemoteIndividualSpikeThreshold = 1.0f;
static float dbg_fNunchuckIndividualSpikeThreshold = 1.0f;
static float dbg_fRemoteFlickThresholds = 2.0f;
static float dbg_fNunchuckFlickThresholds = 2.0f;
static float dbg_fRemoteShakeThresholds = 1.0f;
static float dbg_fNunchuckShakeThresholds = 1.0f;
static unsigned int dbg_uMinimumRemoteShakes = 4;
static unsigned int dbg_uMinimumNunchuckShakes = 4;
static unsigned int dbg_uMinimumBothShakes = 2;
static float dbg_fTimerBetweenToggle = 1.0f;
static ASURA_WII_SPIKES s_aeRemoteInOutIDs[2] = { ASURA_WII_SPIKE_Z_POS, ASURA_WII_SPIKE_Z_NEG };
static ASURA_WII_SPIKES s_aeNunchuckInOutIDs[2] = { ASURA_WII_SPIKE_Z_POS, ASURA_WII_SPIKE_Z_NEG };
static ASURA_WII_SPIKES s_aeRemoteUpDownIDs[2] = { ASURA_WII_SPIKE_Y_POS, ASURA_WII_SPIKE_Y_NEG };
static ASURA_WII_SPIKES s_aeNunchuckUpDownIDs[2] = { ASURA_WII_SPIKE_Y_POS, ASURA_WII_SPIKE_Y_NEG };
static ASURA_WII_SPIKES s_aeRemoteLeftRightIDs[2] = { ASURA_WII_SPIKE_X_POS, ASURA_WII_SPIKE_X_NEG };
static ASURA_WII_SPIKES s_aeNunchuckLeftRightIDs[2] = { ASURA_WII_SPIKE_X_POS, ASURA_WII_SPIKE_X_NEG };
static ASURA_WII_SPIKES s_aeRemoteClockwiseCircleIDs[4] = { ASURA_WII_SPIKE_X_POS, ASURA_WII_SPIKE_Y_POS, ASURA_WII_SPIKE_X_NEG, ASURA_WII_SPIKE_Y_NEG };
static ASURA_WII_SPIKES s_aeRemoteAntiClockwiseCircleIDs[4] = { ASURA_WII_SPIKE_X_POS, ASURA_WII_SPIKE_Y_NEG, ASURA_WII_SPIKE_X_NEG, ASURA_WII_SPIKE_Y_POS };
static ASURA_WII_SPIKES s_aeNunchuckClockwiseCircleIDs[4] = { ASURA_WII_SPIKE_X_POS, ASURA_WII_SPIKE_Y_POS, ASURA_WII_SPIKE_X_NEG, ASURA_WII_SPIKE_Y_NEG };
static ASURA_WII_SPIKES s_aeNunchuckAntiClockwiseCircleIDs[4] = { ASURA_WII_SPIKE_X_POS, ASURA_WII_SPIKE_Y_NEG, ASURA_WII_SPIKE_X_NEG, ASURA_WII_SPIKE_Y_POS };

static inline int DetectSpike(float &fSpikeDetection, const float &fGradient, float fThreshold)
{
    float fLimit = fThreshold;
    if (0.0f != fSpikeDetection) {
        if (fSpikeDetection * fGradient < 0.0f) {
            if (Asura_Maths::Sign(fSpikeDetection) > 0.0f) {
                fSpikeDetection = 0.0f;
                return 1;
            } else {
                fSpikeDetection = 0.0f;
                return -1;
            }
        }
    } else if ((fGradient > 0.0f && Asura_Maths::Abs(fGradient) > fLimit) ||
               (fGradient < 0.0f && Asura_Maths::Abs(fGradient) > fLimit)) {
        fSpikeDetection = Asura_Maths::Sign(fGradient);
    }
    return 0;
}


void Asura_Input::Platform_Initialise()
{
    Asura_Wii_Input::Initialise();
}

void Asura_Input::Platform_Shutdown()
{
    for (unsigned uController = 0; uController < 4; ++uController)
        delete m_apxControllers[uController];
    Asura_Wii_Input::s_bInitialised = false;
}

void Asura_Input::Platform_Update()
{
    if (!Asura_Wii_HomeButtonMenu::IsActive() &&
        Asura_Timers::s_uMilliSecondsSinceStart > 5000) {
        for (unsigned i = Asura_Wii_Input::s_uMaxAllowedControllers; i < 4; ++i)
            WPADDisconnect(i);
    }
}

unsigned Asura_Input::Platform_GetNumConnectedControllers()
{
    return Asura_Wii_Input::GetNumConnectedControllers();
}

void Asura_Wii_Controller::Platform_Update()
{
    memset(m_pfCurrentKeys, 0, m_uNumKeys * sizeof(float));
    unsigned long uDeviceType;
    m_bConnected = WPADProbe(m_uControllerIndex, &uDeviceType) != -1;
    if (!m_bConnected)
        return;
    if (WPADIsDpdEnabled(m_uControllerIndex) && !Asura_Wii_HomeButtonMenu::IsActive())
        KPADDisableDPD(m_uControllerIndex);
    int iKpadReads = KPADRead(m_uControllerIndex, m_axKpadStatus, 16);
    if (Asura_GX::ReadyToDraw() && !Asura_Wii_HomeButtonMenu::IsActive() && iKpadReads) {
    switch (m_axKpadStatus[0].dev_type) {
    case 0:
    case 1:
    case 2:
    case 253:
    case 255:
        m_bExtensionUsable = false;
        break;
    default:
        m_bExtensionUsable = true;
        break;
    }
    m_bNunchuckAttached = m_axKpadStatus[0].dev_type == 1;
    m_pfCurrentKeys[ASURA_WII_KEY_A] = (m_axKpadStatus[0].hold & KPAD_BUTTON_A) ? 1.0f : 0.0f;
    m_pfCurrentKeys[ASURA_WII_KEY_B] = (m_axKpadStatus[0].hold & KPAD_BUTTON_B) ? 1.0f : 0.0f;
    if (m_bNunchuckAttached) {
        m_pfCurrentKeys[ASURA_WII_KEY_C] = (m_axKpadStatus[0].hold & KPAD_BUTTON_C) ? 1.0f : 0.0f;
        m_pfCurrentKeys[ASURA_WII_KEY_Z] = (m_axKpadStatus[0].hold & KPAD_BUTTON_Z) ? 1.0f : 0.0f;
    }
    m_pfCurrentKeys[ASURA_WII_KEY_UP] = (m_axKpadStatus[0].hold & KPAD_BUTTON_UP) ? 1.0f : 0.0f;
    m_pfCurrentKeys[ASURA_WII_KEY_DOWN] = (m_axKpadStatus[0].hold & KPAD_BUTTON_DOWN) ? 1.0f : 0.0f;
    m_pfCurrentKeys[ASURA_WII_KEY_LEFT] = (m_axKpadStatus[0].hold & KPAD_BUTTON_LEFT) ? 1.0f : 0.0f;
    m_pfCurrentKeys[ASURA_WII_KEY_RIGHT] = (m_axKpadStatus[0].hold & KPAD_BUTTON_RIGHT) ? 1.0f : 0.0f;
    m_pfCurrentKeys[ASURA_WII_KEY_PLUS] = (m_axKpadStatus[0].hold & KPAD_BUTTON_PLUS) ? 1.0f : 0.0f;
    m_pfCurrentKeys[ASURA_WII_KEY_MINUS] = (m_axKpadStatus[0].hold & KPAD_BUTTON_MINUS) ? 1.0f : 0.0f;
    m_pfCurrentKeys[ASURA_WII_KEY_ONE] = (m_axKpadStatus[0].hold & KPAD_BUTTON_1) ? 1.0f : 0.0f;
    m_pfCurrentKeys[ASURA_WII_KEY_TWO] = (m_axKpadStatus[0].hold & KPAD_BUTTON_2) ? 1.0f : 0.0f;
    m_pfCurrentKeys[ASURA_WII_KEY_HOME] = (m_axKpadStatus[0].hold & KPAD_BUTTON_HOME) ? 1.0f : 0.0f;
    if (m_bNunchuckAttached) {
        {
            float fStickX = m_axKpadStatus[0].ex_status.fs.stick.x;
            if (fStickX >= 0.0f) {
                m_pfCurrentKeys[ASURA_WII_KEY_STICK_RIGHT] = fStickX;
                m_pfCurrentKeys[ASURA_WII_KEY_STICK_LEFT] = 0.0f;
            } else {
                m_pfCurrentKeys[ASURA_WII_KEY_STICK_RIGHT] = 0.0f;
                m_pfCurrentKeys[ASURA_WII_KEY_STICK_LEFT] = -fStickX;
            }
        }
        {
            float fStickY = m_axKpadStatus[0].ex_status.fs.stick.y;
            if (fStickY >= 0.0f) {
                m_pfCurrentKeys[ASURA_WII_KEY_STICK_UP] = fStickY;
                m_pfCurrentKeys[ASURA_WII_KEY_STICK_DOWN] = 0.0f;
            } else {
                m_pfCurrentKeys[ASURA_WII_KEY_STICK_UP] = 0.0f;
                m_pfCurrentKeys[ASURA_WII_KEY_STICK_DOWN] = -fStickY;
            }
        }
        m_axNunchuckAccSamples[m_uCurrentSample].x = m_axKpadStatus[0].ex_status.fs.acc.x;
        m_axNunchuckAccSamples[m_uCurrentSample].y = m_axKpadStatus[0].ex_status.fs.acc.y;
        m_axNunchuckAccSamples[m_uCurrentSample].z = m_axKpadStatus[0].ex_status.fs.acc.z;
    }
    m_axRemoteAccSamples[m_uCurrentSample].x = m_axKpadStatus[0].acc.x;
    m_axRemoteAccSamples[m_uCurrentSample].y = m_axKpadStatus[0].acc.y;
    m_axRemoteAccSamples[m_uCurrentSample].z = m_axKpadStatus[0].acc.z;
    Asura_Vector_3 xNunchuckAverageAcc = Asura_Maths::ZeroVector3;
    Asura_Vector_3 xRemoteAverageAcc = Asura_Maths::ZeroVector3;
    for (unsigned u = 0; u < 4; ++u) {
        xNunchuckAverageAcc += m_axNunchuckAccSamples[u];
        xRemoteAverageAcc += m_axRemoteAccSamples[u];
    }
    xRemoteAverageAcc *= 0.25f;
    {
        xRemoteAverageAcc.x = Asura_Maths::Sign(xRemoteAverageAcc.x) * Asura_Maths::Max(Asura_Maths::Abs(xRemoteAverageAcc.x) - 0.1f, 0.0f) / 0.9f;
    }
    {
        xRemoteAverageAcc.y = Asura_Maths::Sign(xRemoteAverageAcc.y) * Asura_Maths::Max(Asura_Maths::Abs(xRemoteAverageAcc.y) - 0.1f, 0.0f) / 0.9f;
    }
    {
        xRemoteAverageAcc.z = Asura_Maths::Sign(xRemoteAverageAcc.z) * Asura_Maths::Max(Asura_Maths::Abs(xRemoteAverageAcc.z) - 0.1f, 0.0f) / 0.9f;
    }
    {
        float fRemoteLeftRight = Asura_Maths::ClampToRange(2.0f * -xRemoteAverageAcc.x, -1.0f, 1.0f);
        if (fRemoteLeftRight >= 0.0f) {
            m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_TILT_LEFT_RIGHT_POS] = fRemoteLeftRight;
            m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_TILT_LEFT_RIGHT_NEG] = 0.0f;
        } else {
            m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_TILT_LEFT_RIGHT_POS] = 0.0f;
            m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_TILT_LEFT_RIGHT_NEG] = -fRemoteLeftRight;
        }
    }
    {
        float fRemoteUpDown = Asura_Maths::ClampToRange(2.0f * xRemoteAverageAcc.z, -1.0f, 1.0f);
        if (fRemoteUpDown >= 0.0f) {
            m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_TILT_UP_DOWN_POS] = fRemoteUpDown;
            m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_TILT_UP_DOWN_NEG] = 0.0f;
        } else {
            m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_TILT_UP_DOWN_POS] = 0.0f;
            m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_TILT_UP_DOWN_NEG] = -fRemoteUpDown;
        }
    }
    xNunchuckAverageAcc *= 0.25f;
    {
        xNunchuckAverageAcc.x = Asura_Maths::Sign(xNunchuckAverageAcc.x) * Asura_Maths::Max(Asura_Maths::Abs(xNunchuckAverageAcc.x) - 0.1f, 0.0f) / 0.9f;
    }
    {
        xNunchuckAverageAcc.y = Asura_Maths::Sign(xNunchuckAverageAcc.y) * Asura_Maths::Max(Asura_Maths::Abs(xNunchuckAverageAcc.y) - 0.1f, 0.0f) / 0.9f;
    }
    {
        xNunchuckAverageAcc.z = Asura_Maths::Sign(xNunchuckAverageAcc.z) * Asura_Maths::Max(Asura_Maths::Abs(xNunchuckAverageAcc.z) - 0.1f, 0.0f) / 0.9f;
    }
    {
        float fNunchuckLeftRight = Asura_Maths::ClampToRange(2.0f * -xNunchuckAverageAcc.x, -1.0f, 1.0f);
        if (fNunchuckLeftRight >= 0.0f) {
            m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_TILT_LEFT_RIGHT_POS] = fNunchuckLeftRight;
            m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_TILT_LEFT_RIGHT_NEG] = 0.0f;
        } else {
            m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_TILT_LEFT_RIGHT_POS] = 0.0f;
            m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_TILT_LEFT_RIGHT_NEG] = -fNunchuckLeftRight;
        }
    }
    {
        float fNunchuckUpDown = Asura_Maths::ClampToRange(2.0f * xNunchuckAverageAcc.z, -1.0f, 1.0f);
        if (fNunchuckUpDown >= 0.0f) {
            m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_TILT_UP_DOWN_POS] = fNunchuckUpDown;
            m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_TILT_UP_DOWN_NEG] = 0.0f;
        } else {
            m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_TILT_UP_DOWN_POS] = 0.0f;
            m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_TILT_UP_DOWN_NEG] = -fNunchuckUpDown;
        }
    }
    unsigned uPreviousSample = (m_uCurrentSample - 1) % 4;
    Asura_Vector_3 xRemoteCurrGradient = m_axRemoteAccSamples[m_uCurrentSample] - m_axRemoteAccSamples[uPreviousSample];
    Asura_Vector_3 xNunchuckCurrGradient = m_axNunchuckAccSamples[m_uCurrentSample] - m_axNunchuckAccSamples[uPreviousSample];
    bool abRemoteInOutSpikes[ASURA_WII_NUM_SPIKES];
    bool abNunchuckInOutSpikes[ASURA_WII_NUM_SPIKES];
    bool abRemoteUpDownSpikes[ASURA_WII_NUM_SPIKES];
    bool abNunchuckUpDownSpikes[ASURA_WII_NUM_SPIKES];
    bool abRemoteLeftRightSpikes[ASURA_WII_NUM_SPIKES];
    bool abNunchuckLeftRightSpikes[ASURA_WII_NUM_SPIKES];
    bool abRemoteClockwiseCircleSpikes[ASURA_WII_NUM_SPIKES];
    bool abRemoteAntiClockwiseCircleSpikes[ASURA_WII_NUM_SPIKES];
    bool abNunchuckClockwiseCircleSpikes[ASURA_WII_NUM_SPIKES];
    bool abNunchuckAntiClockwiseCircleSpikes[ASURA_WII_NUM_SPIKES];
    for (unsigned uAxis = 0; uAxis < 3; ++uAxis) {
        unsigned uSpike = uAxis * 2;
        int iSpike = DetectSpike((&m_xRemoteIndividualFlickSpikeDetection.x)[uAxis], (&xRemoteCurrGradient.x)[uAxis], dbg_fRemoteIndividualSpikeThreshold);
        if (iSpike == 1)
            m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_FLICK_X_POS + uSpike] = 1.0f;
        else if (iSpike == -1)
            m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_FLICK_X_NEG + uSpike] = 1.0f;
        iSpike = DetectSpike((&m_xNunchuckIndividualFlickSpikeDetection.x)[uAxis], (&xNunchuckCurrGradient.x)[uAxis], dbg_fNunchuckIndividualSpikeThreshold);
        if (iSpike == 1)
            m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_FLICK_X_POS + uSpike] = 1.0f;
        else if (iSpike == -1)
            m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_FLICK_X_NEG + uSpike] = 1.0f;
        if (DetectSpike((&m_xRemoteFlickSpikeDetection.x)[uAxis], (&xRemoteCurrGradient.x)[uAxis], dbg_fRemoteFlickThresholds))
            m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_FLICK] = 1.0f;
        if (DetectSpike((&m_xNunchuckFlickSpikeDetection.x)[uAxis], (&xNunchuckCurrGradient.x)[uAxis], dbg_fNunchuckFlickThresholds))
            m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_FLICK] = 1.0f;
        if (m_uNumberOfRemoteSpikes && m_fRemoteShakeTimer > 0.0f) {
            if (DetectSpike((&m_xRemoteShakeSpikeDetection.x)[uAxis], (&xRemoteCurrGradient.x)[uAxis], dbg_fRemoteShakeThresholds)) {
                m_fRemoteShakeTimer = 0.5f;
                ++m_uNumberOfRemoteSpikes;
            } else {
                m_fRemoteShakeTimer -= Asura_Timers::GetFrameTime();
                if (m_fRemoteShakeTimer < 0.0f)
                    m_fRemoteShakeTimer = 0.0f;
            }
        } else if (0.0f == m_fRemoteShakeTimer && m_uNumberOfRemoteSpikes) {
            m_uNumberOfRemoteSpikes = 0;
        } else if (DetectSpike((&m_xRemoteShakeSpikeDetection.x)[uAxis], (&xRemoteCurrGradient.x)[uAxis], dbg_fRemoteShakeThresholds)) {
            m_fRemoteShakeTimer = 0.5f;
            ++m_uNumberOfRemoteSpikes;
        }
        if (m_uNumberOfNunchuckSpikes && m_fNunchuckShakeTimer > 0.0f) {
            if (DetectSpike((&m_xNunchuckShakeSpikeDetection.x)[uAxis], (&xNunchuckCurrGradient.x)[uAxis], dbg_fNunchuckShakeThresholds)) {
                m_fNunchuckShakeTimer = 0.5f;
                ++m_uNumberOfNunchuckSpikes;
            } else {
                m_fNunchuckShakeTimer -= Asura_Timers::GetFrameTime();
                if (m_fNunchuckShakeTimer < 0.0f)
                    m_fNunchuckShakeTimer = 0.0f;
            }
        } else if (0.0f == m_fNunchuckShakeTimer && m_uNumberOfNunchuckSpikes) {
            m_uNumberOfNunchuckSpikes = 0;
        } else if (DetectSpike((&m_xNunchuckShakeSpikeDetection.x)[uAxis], (&xNunchuckCurrGradient.x)[uAxis], dbg_fNunchuckShakeThresholds)) {
            m_fNunchuckShakeTimer = 0.5f;
            ++m_uNumberOfNunchuckSpikes;
        }
        iSpike = DetectSpike((&m_xRemoteInOutSpikeDetection.x)[uAxis], (&xRemoteCurrGradient.x)[uAxis], 0.2f);
        abRemoteInOutSpikes[uSpike] = iSpike == 1;
        abRemoteInOutSpikes[uSpike + 1] = iSpike == -1;
        iSpike = DetectSpike((&m_xNunchuckInOutSpikeDetection.x)[uAxis], (&xNunchuckCurrGradient.x)[uAxis], 0.2f);
        abNunchuckInOutSpikes[uSpike] = iSpike == 1;
        abNunchuckInOutSpikes[uSpike + 1] = iSpike == -1;
        iSpike = DetectSpike((&m_xRemoteUpDownSpikeDetection.x)[uAxis], (&xRemoteCurrGradient.x)[uAxis], 0.4f);
        abRemoteUpDownSpikes[uSpike] = iSpike == 1;
        abRemoteUpDownSpikes[uSpike + 1] = iSpike == -1;
        iSpike = DetectSpike((&m_xNunchuckUpDownSpikeDetection.x)[uAxis], (&xNunchuckCurrGradient.x)[uAxis], 0.4f);
        abNunchuckUpDownSpikes[uSpike] = iSpike == 1;
        abNunchuckUpDownSpikes[uSpike + 1] = iSpike == -1;
        iSpike = DetectSpike((&m_xRemoteLeftRightSpikeDetection.x)[uAxis], (&xRemoteCurrGradient.x)[uAxis], 0.4f);
        abRemoteLeftRightSpikes[uSpike] = iSpike == 1;
        abRemoteLeftRightSpikes[uSpike + 1] = iSpike == -1;
        iSpike = DetectSpike((&m_xNunchuckLeftRightSpikeDetection.x)[uAxis], (&xNunchuckCurrGradient.x)[uAxis], 0.4f);
        abNunchuckLeftRightSpikes[uSpike] = iSpike == 1;
        abNunchuckLeftRightSpikes[uSpike + 1] = iSpike == -1;
        iSpike = DetectSpike((&m_xRemoteClockwiseCircleSpikeDetection.x)[uAxis], (&xRemoteCurrGradient.x)[uAxis], 0.2f);
        abRemoteClockwiseCircleSpikes[uSpike] = iSpike == 1;
        abRemoteClockwiseCircleSpikes[uSpike + 1] = iSpike == -1;
        iSpike = DetectSpike((&m_xRemoteAntiClockwiseCircleSpikeDetection.x)[uAxis], (&xRemoteCurrGradient.x)[uAxis], 0.2f);
        abRemoteAntiClockwiseCircleSpikes[uSpike] = iSpike == 1;
        abRemoteAntiClockwiseCircleSpikes[uSpike + 1] = iSpike == -1;
        iSpike = DetectSpike((&m_xNunchuckClockwiseCircleSpikeDetection.x)[uAxis], (&xNunchuckCurrGradient.x)[uAxis], 0.2f);
        abNunchuckClockwiseCircleSpikes[uSpike] = iSpike == 1;
        abNunchuckClockwiseCircleSpikes[uSpike + 1] = iSpike == -1;
        iSpike = DetectSpike((&m_xNunchuckAntiClockwiseCircleSpikeDetection.x)[uAxis], (&xNunchuckCurrGradient.x)[uAxis], 0.2f);
        abNunchuckAntiClockwiseCircleSpikes[uSpike] = iSpike == 1;
        abNunchuckAntiClockwiseCircleSpikes[uSpike + 1] = iSpike == -1;
    }
    if (m_fToggleTimer > 0.0f) {
        m_fToggleTimer -= Asura_Timers::s_fFrameTime;
        if (m_fToggleTimer < 0.0f)
            m_fToggleTimer = 0.0f;
    } else if (m_uNumberOfRemoteSpikes >= dbg_uMinimumBothShakes && m_uNumberOfNunchuckSpikes >= dbg_uMinimumBothShakes &&
               0.0f == m_fToggleTimer) {
        m_pfCurrentKeys[ASURA_WII_KEY_BOTH_SHAKE] = 1.0f;
        m_uNumberOfRemoteSpikes = 0;
        m_uNumberOfNunchuckSpikes = 0;
        m_fToggleTimer = dbg_fTimerBetweenToggle;
    }
    if (m_uNumberOfRemoteSpikes >= dbg_uMinimumRemoteShakes && 0.0f == m_fToggleTimer) {
        m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_SHAKE] = 1.0f;
        m_uNumberOfRemoteSpikes = 0;
    }
    if (m_uNumberOfNunchuckSpikes >= dbg_uMinimumNunchuckShakes && 0.0f == m_fToggleTimer) {
        m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_SHAKE] = 1.0f;
        m_uNumberOfNunchuckSpikes = 0;
    }
    if (m_uNumRemoteInOutSpikes) {
        unsigned uNextSpikeID = (m_uCurrentRemoteInOutSpike + 1) % 2;
        if (abRemoteInOutSpikes[s_aeRemoteInOutIDs[uNextSpikeID]]) {
            m_uCurrentRemoteInOutSpike = uNextSpikeID;
            m_fLastRemoteInOutSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            ++m_uNumRemoteInOutSpikes;
        } else if (Asura_Timers::s_fLocalUnscaledTime > m_fLastRemoteInOutSpikeTime + 0.5f) {
            m_uNumRemoteInOutSpikes = 0;
        }
    } else {
        for (unsigned uSpike = 0; uSpike < 2; ++uSpike) {
            if (abRemoteInOutSpikes[s_aeRemoteInOutIDs[uSpike]]) {
                m_uCurrentRemoteInOutSpike = uSpike;
                m_uNumRemoteInOutSpikes = 1;
                m_fLastRemoteInOutSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            }
        }
    }
    if (m_uNumRemoteInOutSpikes >= 3) {
        m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_THRUST] = 1.0f;
        m_uNumRemoteInOutSpikes = 0;
    }
    if (m_uNumNunchuckInOutSpikes) {
        unsigned uNextSpikeID = (m_uCurrentNunchuckInOutSpike + 1) % 2;
        if (abNunchuckInOutSpikes[s_aeNunchuckInOutIDs[uNextSpikeID]]) {
            m_uCurrentNunchuckInOutSpike = uNextSpikeID;
            m_fLastNunchuckInOutSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            ++m_uNumNunchuckInOutSpikes;
        } else if (Asura_Timers::s_fLocalUnscaledTime > m_fLastNunchuckInOutSpikeTime + 0.5f) {
            m_uNumNunchuckInOutSpikes = 0;
        }
    } else {
        for (unsigned uSpike = 0; uSpike < 2; ++uSpike) {
            if (abNunchuckInOutSpikes[s_aeNunchuckInOutIDs[uSpike]]) {
                m_uCurrentNunchuckInOutSpike = uSpike;
                m_uNumNunchuckInOutSpikes = 1;
                m_fLastNunchuckInOutSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            }
        }
    }
    if (m_uNumNunchuckInOutSpikes >= 3) {
        m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_THRUST] = 1.0f;
        m_uNumNunchuckInOutSpikes = 0;
    }
    if (m_uNumRemoteUpDownSpikes) {
        unsigned uNextSpikeID = (m_uCurrentRemoteUpDownSpike + 1) % 2;
        if (abRemoteUpDownSpikes[s_aeRemoteUpDownIDs[uNextSpikeID]]) {
            m_uCurrentRemoteUpDownSpike = uNextSpikeID;
            m_fLastRemoteUpDownSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            ++m_uNumRemoteUpDownSpikes;
        } else if (Asura_Timers::s_fLocalUnscaledTime > m_fLastRemoteUpDownSpikeTime + 0.5f) {
            m_uNumRemoteUpDownSpikes = 0;
        }
    } else {
        for (unsigned uSpike = 0; uSpike < 2; ++uSpike) {
            if (abRemoteUpDownSpikes[s_aeRemoteUpDownIDs[uSpike]]) {
                m_uCurrentRemoteUpDownSpike = uSpike;
                m_uNumRemoteUpDownSpikes = 1;
                m_fLastRemoteUpDownSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            }
        }
    }
    if (m_uNumRemoteUpDownSpikes >= 4) {
        m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_SWING_UP_DOWN] = 1.0f;
        m_uNumRemoteUpDownSpikes = 0;
    }
    if (m_uNumNunchuckUpDownSpikes) {
        unsigned uNextSpikeID = (m_uCurrentNunchuckUpDownSpike + 1) % 2;
        if (abNunchuckUpDownSpikes[s_aeNunchuckUpDownIDs[uNextSpikeID]]) {
            m_uCurrentNunchuckUpDownSpike = uNextSpikeID;
            m_fLastNunchuckUpDownSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            ++m_uNumNunchuckUpDownSpikes;
        } else if (Asura_Timers::s_fLocalUnscaledTime > m_fLastNunchuckUpDownSpikeTime + 0.5f) {
            m_uNumNunchuckUpDownSpikes = 0;
        }
    } else {
        for (unsigned uSpike = 0; uSpike < 2; ++uSpike) {
            if (abNunchuckUpDownSpikes[s_aeNunchuckUpDownIDs[uSpike]]) {
                m_uCurrentNunchuckUpDownSpike = uSpike;
                m_uNumNunchuckUpDownSpikes = 1;
                m_fLastNunchuckUpDownSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            }
        }
    }
    if (m_uNumNunchuckUpDownSpikes >= 4) {
        m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_SWING_UP_DOWN] = 1.0f;
        m_uNumNunchuckUpDownSpikes = 0;
    }
    if (m_uNumRemoteLeftRightSpikes) {
        unsigned uNextSpikeID = (m_uCurrentRemoteLeftRightSpike + 1) % 2;
        if (abRemoteLeftRightSpikes[s_aeRemoteLeftRightIDs[uNextSpikeID]]) {
            m_uCurrentRemoteLeftRightSpike = uNextSpikeID;
            m_fLastRemoteLeftRightSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            ++m_uNumRemoteLeftRightSpikes;
        } else if (Asura_Timers::s_fLocalUnscaledTime > m_fLastRemoteLeftRightSpikeTime + 0.5f) {
            m_uNumRemoteLeftRightSpikes = 0;
        }
    } else {
        for (unsigned uSpike = 0; uSpike < 2; ++uSpike) {
            if (abRemoteLeftRightSpikes[s_aeRemoteLeftRightIDs[uSpike]]) {
                m_uCurrentRemoteLeftRightSpike = uSpike;
                m_uNumRemoteLeftRightSpikes = 1;
                m_fLastRemoteLeftRightSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            }
        }
    }
    if (m_uNumRemoteLeftRightSpikes >= 3) {
        m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_SWING_LEFT_RIGHT] = 1.0f;
        m_uNumRemoteLeftRightSpikes = 0;
    }
    if (m_uNumNunchuckLeftRightSpikes) {
        unsigned uNextSpikeID = (m_uCurrentNunchuckLeftRightSpike + 1) % 2;
        if (abNunchuckLeftRightSpikes[s_aeNunchuckLeftRightIDs[uNextSpikeID]]) {
            m_uCurrentNunchuckLeftRightSpike = uNextSpikeID;
            m_fLastNunchuckLeftRightSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            ++m_uNumNunchuckLeftRightSpikes;
        } else if (Asura_Timers::s_fLocalUnscaledTime > m_fLastNunchuckLeftRightSpikeTime + 0.5f) {
            m_uNumNunchuckLeftRightSpikes = 0;
        }
    } else {
        for (unsigned uSpike = 0; uSpike < 2; ++uSpike) {
            if (abNunchuckLeftRightSpikes[s_aeNunchuckLeftRightIDs[uSpike]]) {
                m_uCurrentNunchuckLeftRightSpike = uSpike;
                m_uNumNunchuckLeftRightSpikes = 1;
                m_fLastNunchuckLeftRightSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            }
        }
    }
    if (m_uNumNunchuckLeftRightSpikes >= 3) {
        m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_SWING_LEFT_RIGHT] = 1.0f;
        m_uNumNunchuckLeftRightSpikes = 0;
    }
    if (m_uNumRemoteClockwiseCircleSpikes) {
        unsigned uNextSpikeID = (m_uCurrentRemoteClockwiseCircleSpike + 1) % 4;
        if (abRemoteClockwiseCircleSpikes[s_aeRemoteClockwiseCircleIDs[uNextSpikeID]]) {
            m_uCurrentRemoteClockwiseCircleSpike = uNextSpikeID;
            m_fLastRemoteClockwiseCircleSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            ++m_uNumRemoteClockwiseCircleSpikes;
        } else if (Asura_Timers::s_fLocalUnscaledTime > m_fLastRemoteClockwiseCircleSpikeTime + 0.5f) {
            m_uNumRemoteClockwiseCircleSpikes = 0;
        }
    } else {
        for (unsigned uSpike = 0; uSpike < 4; ++uSpike) {
            if (abRemoteClockwiseCircleSpikes[s_aeRemoteClockwiseCircleIDs[uSpike]]) {
                m_uCurrentRemoteClockwiseCircleSpike = uSpike;
                m_uNumRemoteClockwiseCircleSpikes = 1;
                m_fLastRemoteClockwiseCircleSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            }
        }
    }
    if (m_uNumRemoteClockwiseCircleSpikes >= 5) {
        m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_CIRCLE_CLOCKWISE] = 1.0f;
        m_uNumRemoteClockwiseCircleSpikes = 0;
    }
    if (m_uNumRemoteAntiClockwiseCircleSpikes) {
        unsigned uNextSpikeID = (m_uCurrentRemoteAntiClockwiseCircleSpike + 1) % 4;
        if (abRemoteAntiClockwiseCircleSpikes[s_aeRemoteAntiClockwiseCircleIDs[uNextSpikeID]]) {
            m_uCurrentRemoteAntiClockwiseCircleSpike = uNextSpikeID;
            m_fLastRemoteAntiClockwiseCircleSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            ++m_uNumRemoteAntiClockwiseCircleSpikes;
        } else if (Asura_Timers::s_fLocalUnscaledTime > m_fLastRemoteAntiClockwiseCircleSpikeTime + 0.5f) {
            m_uNumRemoteAntiClockwiseCircleSpikes = 0;
        }
    } else {
        for (unsigned uSpike = 0; uSpike < 4; ++uSpike) {
            if (abRemoteAntiClockwiseCircleSpikes[s_aeRemoteAntiClockwiseCircleIDs[uSpike]]) {
                m_uCurrentRemoteAntiClockwiseCircleSpike = uSpike;
                m_uNumRemoteAntiClockwiseCircleSpikes = 1;
                m_fLastRemoteAntiClockwiseCircleSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            }
        }
    }
    if (m_uNumRemoteAntiClockwiseCircleSpikes >= 5) {
        m_pfCurrentKeys[ASURA_WII_KEY_REMOTE_CIRCLE_ANTICLOCKWISE] = 1.0f;
        m_uNumRemoteAntiClockwiseCircleSpikes = 0;
    }
    if (m_uNumNunchuckClockwiseCircleSpikes) {
        unsigned uNextSpikeID = (m_uCurrentNunchuckClockwiseCircleSpike + 1) % 4;
        if (abNunchuckClockwiseCircleSpikes[s_aeNunchuckClockwiseCircleIDs[uNextSpikeID]]) {
            m_uCurrentNunchuckClockwiseCircleSpike = uNextSpikeID;
            m_fLastNunchuckClockwiseCircleSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            ++m_uNumNunchuckClockwiseCircleSpikes;
        } else if (Asura_Timers::s_fLocalUnscaledTime > m_fLastNunchuckClockwiseCircleSpikeTime + 0.5f) {
            m_uNumNunchuckClockwiseCircleSpikes = 0;
        }
    } else {
        for (unsigned uSpike = 0; uSpike < 4; ++uSpike) {
            if (abNunchuckClockwiseCircleSpikes[s_aeNunchuckClockwiseCircleIDs[uSpike]]) {
                m_uCurrentNunchuckClockwiseCircleSpike = uSpike;
                m_uNumNunchuckClockwiseCircleSpikes = 1;
                m_fLastNunchuckClockwiseCircleSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            }
        }
    }
    if (m_uNumNunchuckClockwiseCircleSpikes >= 5) {
        m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_CIRCLE_CLOCKWISE] = 1.0f;
        m_uNumNunchuckClockwiseCircleSpikes = 0;
    }
    if (m_uNumNunchuckAntiClockwiseCircleSpikes) {
        unsigned uNextSpikeID = (m_uCurrentNunchuckAntiClockwiseCircleSpike + 1) % 4;
        if (abNunchuckAntiClockwiseCircleSpikes[s_aeNunchuckAntiClockwiseCircleIDs[uNextSpikeID]]) {
            m_uCurrentNunchuckAntiClockwiseCircleSpike = uNextSpikeID;
            m_fLastNunchuckAntiClockwiseCircleSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            ++m_uNumNunchuckAntiClockwiseCircleSpikes;
        } else if (Asura_Timers::s_fLocalUnscaledTime > m_fLastNunchuckAntiClockwiseCircleSpikeTime + 0.5f) {
            m_uNumNunchuckAntiClockwiseCircleSpikes = 0;
        }
    } else {
        for (unsigned uSpike = 0; uSpike < 4; ++uSpike) {
            if (abNunchuckAntiClockwiseCircleSpikes[s_aeNunchuckAntiClockwiseCircleIDs[uSpike]]) {
                m_uCurrentNunchuckAntiClockwiseCircleSpike = uSpike;
                m_uNumNunchuckAntiClockwiseCircleSpikes = 1;
                m_fLastNunchuckAntiClockwiseCircleSpikeTime = Asura_Timers::s_fLocalUnscaledTime;
            }
        }
    }
    if (m_uNumNunchuckAntiClockwiseCircleSpikes >= 5) {
        m_pfCurrentKeys[ASURA_WII_KEY_NUNCHUK_CIRCLE_ANTICLOCKWISE] = 1.0f;
        m_uNumNunchuckAntiClockwiseCircleSpikes = 0;
    }
    if (++m_uCurrentSample >= 4)
        m_uCurrentSample = 0;
    }
}

bool Asura_Wii_Controller::HasAnyKeyBeenPressed() const
{
    for (unsigned key = 0; key < 12; ++key)
        if (KeyPressed(key))
            return true;
    return false;
}

bool Asura_Wii_Controller::DebouncedHasAnyKeyBeenPressed() const
{
    for (unsigned key = 0; key < 12; ++key)
        if (DebouncedKey(key))
            return true;
    return false;
}

bool Asura_Wii_Input::s_bInitialised;
unsigned Asura_Wii_Input::s_uMaxAllowedControllers = 4;

void Asura_Wii_Input::Initialise()
{
    WPADRegisterAllocator(WPAD_Alloc, WPAD_Free);
    WPADSetAutoSleepTime(15);
    KPADInit();
    KPADReset();
    KPADSetPosParam(0, 0.15f, 0.75f);
    KPADSetHoriParam(0, 0.0f, 1.0f);
    KPADSetDistParam(0, 0.0f, 1.0f);
    KPADSetAccParam(0, 0.1f, 1.0f);
    KPADSetBtnRepeat(0, 0.75f, 0.25f);
    s_bInitialised = true;
    for (unsigned int uController = 0; uController < 4; ++uController)
        new Asura_Wii_Controller(uController);
    Asura_CommandConsole::AddVar(L"WiiControls.GestureTuning.RemoteFlickThreshold", &dbg_fRemoteIndividualSpikeThreshold,
                                 1.0f, 5.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"WiiControls.GestureTuning.NunchuckFlickThreshold", &dbg_fNunchuckIndividualSpikeThreshold,
                                 1.0f, 5.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"WiiControls.GestureTuning.MinRemoteShakes", &dbg_uMinimumRemoteShakes, 3, 15,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"WiiControls.GestureTuning.MinNunchuckShakes", &dbg_uMinimumNunchuckShakes, 3, 15,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"WiiControls.GestureTuning.MinBothShakes", &dbg_uMinimumBothShakes, 2, 15,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"WiiControls.GestureTuning.TimerBetweenToggle", &dbg_fTimerBetweenToggle,
                                 1.0f, 2.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"WiiControls.GestureTuning.Flicks", &dbg_fRemoteFlickThresholds,
                                 0.5f, 10.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"WiiControls.GestureTuning.Shakes", &dbg_fRemoteShakeThresholds,
                                 0.5f, 10.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

void *Asura_Wii_Input::WPAD_Alloc(unsigned long size)
{
    return Asura_Wii_MEM2::Allocate(size, true);
}

unsigned char Asura_Wii_Input::WPAD_Free(void *memory)
{
    Asura_Wii_MEM2::Free(memory);
    return 1;
}

unsigned Asura_Wii_Input::GetNumConnectedControllers()
{
    for (unsigned i = 0; i < 4; ++i) {
        Asura_Wii_Controller *controller =
            static_cast<Asura_Wii_Controller *>(Asura_Input::GetController(i));
        if (!controller || !controller->IsConnected())
            return i;
    }
    return 4;
}
