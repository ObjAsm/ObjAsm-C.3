; ==================================================================================================
; Title:      DxSpaceGame_Sound.inc
; Author:     G. Friedrich
; Version:    See DxSpaceGame.asm
; Purpose:    Sound effects of DxSpaceGame. The recipes below are synthesized at the start and
;             mixed by the SoundMixer object (..\Common\SoundMixer.inc).
; Notes:      - Snd_At places an effect in the world relative to the player ship.
;             - The engine is a loop on loop voice 0 (SoundMixer.PlayLoop).
;             - Without an audio device the game runs silently.
; ==================================================================================================


;Sound effects, in the order of SynthTable
SND_LASER       equ   0
SND_ENEMY_LASER equ   1
SND_TORPEDO     equ   2
SND_HIT         equ   3
SND_SHIELD      equ   4
SND_EXPLOSION   equ   5
SND_ENGINE      equ   6
SND_BEEP        equ   7
SND_ALERT       equ   8
SND_CHIME       equ   9
SND_BOOST       equ   10
SND_COUNT       equ   11

SND_LOOP_ENGINE equ   0                                 ;Loop voice of the engine

.const
;                 Dur   Wave           F0      F1      Tone  Noise Cut0   Cut1   Att    Decay Vol
SynthTable  SYNTH {0.18, WAVE_SQUARE,   1500.0, 320.0,  0.55, 0.08, 0.45,  0.20,  0.002, 16.0, 0.55}  ;Laser
            SYNTH {0.24, WAVE_SAW,      760.0,  150.0,  0.60, 0.10, 0.30,  0.10,  0.002, 12.0, 0.60}  ;Vorr laser
            SYNTH {0.90, WAVE_SINE,     180.0,  620.0,  0.30, 0.80, 0.05,  0.30,  0.060, 3.5,  0.80}  ;Torpedo
            SYNTH {0.14, WAVE_SQUARE,   180.0,  60.0,   0.40, 0.90, 0.60,  0.15,  0.001, 28.0, 0.90}  ;Hit
            SYNTH {0.35, WAVE_TRIANGLE, 980.0,  340.0,  0.70, 0.20, 0.50,  0.30,  0.004, 9.0,  0.60}  ;Shield
            SYNTH {2.40, WAVE_SINE,     70.0,   28.0,   0.55, 1.00, 0.22,  0.015, 0.004, 1.9,  1.00}  ;Explosion
            SYNTH {1.00, WAVE_SAW,      55.0,   55.0,   0.35, 0.60, 0.04,  0.04,  0.000, 0.0,  0.70}  ;Engine loop
            SYNTH {0.08, WAVE_SINE,     1320.0, 1320.0, 0.60, 0.00, 1.00,  1.00,  0.002, 25.0, 0.45}  ;Beep
            SYNTH {0.60, WAVE_SQUARE,   440.0,  880.0,  0.50, 0.00, 0.20,  0.20,  0.010, 3.5,  0.50}  ;Alert
            SYNTH {0.90, WAVE_TRIANGLE, 880.0,  880.0,  0.70, 0.00, 1.00,  1.00,  0.004, 4.0,  0.55}  ;Chime
            SYNTH {0.70, WAVE_SAW,      90.0,   140.0,  0.25, 0.90, 0.03,  0.35,  0.120, 2.8,  0.80}  ;Boost

.data
bSoundOn        DWORD   TRUE                            ;Switched with the Game menu
pSound          $ObjPtr(SoundMixer)   NULL              ;Created in start
pPad            $ObjPtr(XInputPad)    NULL
bPadInvertY     DWORD   FALSE                           ;Stick up = nose down

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  Snd_At
; Purpose:    Start a sound effect at a place in the world: quieter with the distance to the
;             player ship and panned to its side.
; Arguments:  Arg1: SND_xxx.
;             Arg2: -> DXVECTOR3 position.
;             Arg3: Volume at a short distance.
;             Arg4: Pitch.
; Return:     Nothing.

Snd_At proc dSound:DWORD, pPos:POINTER, r4Vol:REAL4, r4Pitch:REAL4
  local vLocal:DXVECTOR3, r4Pan:REAL4, r4Att:REAL4

  .if bSoundOn == FALSE
    ret
  .endif
  invoke LocalOf, offset Ships, pPos, addr vLocal
  invoke DXM_Vec3Length, addr vLocal
  ;Attenuation 90 / (90 + d), silent beyond 1400 units
  comiss xmm0, $CReal4(1400.0)
  .if !CARRY?
    ret
  .endif
  movss xmm1, xmm0
  addss xmm1, $CReal4(90.0)
  movss xmm2, $CReal4(90.0)
  divss xmm2, xmm1
  mulss xmm2, r4Vol
  movss r4Att, xmm2
  ;Pan = x / (d + 20)
  addss xmm0, $CReal4(20.0)
  movss xmm1, vLocal.x
  divss xmm1, xmm0
  minss xmm1, $CReal4(0.85)
  maxss xmm1, $CReal4(-0.85)
  movss r4Pan, xmm1
  OCall pSound::SoundMixer.Play, dSound, r4Att, r4Pan, r4Pitch
  ret
Snd_At endp
