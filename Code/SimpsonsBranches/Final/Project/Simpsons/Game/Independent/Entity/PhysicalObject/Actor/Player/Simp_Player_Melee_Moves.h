#ifndef SIMP_PLAYER_MELEE_MOVES_H
#define SIMP_PLAYER_MELEE_MOVES_H

// Player melee moves: three-punch combo with run-out windows, the combo's jump finish, radial attack, melee
// idle, jump attack. Damage and reach come from the player's metrics.
#include "Simp_Moves.h"

class Simp_Message_Actor_BeginMeleeAttack;

// Player melee attack. Damage, range, height and width come from the player's metrics.
class Simp_Player_Move_Melee : public Simp_Move_Melee {
public:
    Simp_Player_Move_Melee(Simp_Movement_System *pxParentSystem, unsigned int uHash)
        : Simp_Move_Melee(pxParentSystem, uHash) {}
    virtual void FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *pxData);
};

// Melee idle. The player stays ready after a punch until it's been idle long enough or moves.
class Simp_Move_Melee_Idle : public Simp_Move {
public:
    Simp_Move_Melee_Idle(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const { xVelocity.Zero(); }
    virtual bool HasFinished() const;
};

// First punch of the combo (the buddy AI's punch too).
class Simp_Move_Punch : public Simp_Player_Move_Melee {
public:
    Simp_Move_Punch(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);

    bool m_bIsBuddyAI;                                       // 0x93
};

// Run-out after the first punch. The second punch continues the combo during it.
class Simp_Move_Punch_RunExit : public Simp_Move {
public:
    Simp_Move_Punch_RunExit(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;

    float m_fContinueComboTimer;                             // 0x94
};

// Second punch of the combo.
class Simp_Move_Punch_Combo_2 : public Simp_Player_Move_Melee {
public:
    Simp_Move_Punch_Combo_2(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);

    bool m_bIsBuddyAI;                                       // 0x93
};

// Run-out after the second punch. The third punch finishes the combo during it.
class Simp_Move_Punch_Combo_2_RunExit : public Simp_Move {
public:
    Simp_Move_Punch_Combo_2_RunExit(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;

    float m_fContinueComboTimer;                             // 0x94
};

// Third punch, the combo finisher.
class Simp_Move_Punch_Combo_3 : public Simp_Player_Move_Melee {
public:
    Simp_Move_Punch_Combo_3(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *pxData);

    bool m_bIsBuddyAI;                                       // 0x93
};

// Combo finish while jumping, once the player has enough power.
class Simp_Move_Punch_Combo_Jump : public Simp_Player_Move_Melee {
public:
    Simp_Move_Punch_Combo_Jump(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *pxData);
};

// Radial attack: Bart's Bartman, Lisa's saxophone, Marge's horn. Each one costs power.
class Simp_Move_Radial_Attack : public Simp_Player_Move_Melee {
public:
    Simp_Move_Radial_Attack(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
    virtual void Finish();
    virtual void FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *pxData);

    int m_iSoundHandle;                                      // 0x94 Lisa's saxophone sound
};

// Attack from the air after a jump. Pushes the player down.
class Simp_Move_JumpAttack : public Simp_Player_Move_Melee {
public:
    Simp_Move_JumpAttack(Simp_Movement_System *pxParentSystem);
    static unsigned int GetClassHash() { return 0x7b7de75eu; }   // "Simp_Move_JumpAttack"
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual void FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *pxData);
};

#endif
