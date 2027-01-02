/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   This source code contains proprietary and confidential information of
*   Valve LLC and its suppliers.  Access to this code is restricted to
*   persons who have executed a written SDK license with Valve.  Any access,
*   use or distribution of this code by or to any unlicensed person is illegal.
*
****/
//=========================================================
// hgrunt
//=========================================================

//=========================================================
// Hit groups!	
//=========================================================
/*

  1 - Head
  2 - Stomach
  3 - Gun

*/

#pragma once

#include	"extdll.h"
#include	"plane.h"
#include	"util.h"
#include	"cbase.h"
#include	"monsters.h"
#include	"schedule.h"
#include	"animation.h"
#include	"squadmonster.h"
#include	"weapons.h"
#include	"talkmonster.h"
#include	"soundent.h"
#include	"effects.h"
#include	"customentity.h"
#include	"ggrenade.h"

int g_fGruntQuestion;				// true if an idle grunt asked a question. Cleared when someone answers.

//=========================================================
// monster-specific DEFINE's
//=========================================================
#define GRUNT_CLIP_SIZE					36 // how many bullets in a clip? - NOTE: 3 round burst sound, so keep as 3 * x!
#define GRUNT_VOL						0.35		// volume of grunt sounds
#define GRUNT_ATTN						ATTN_NORM	// attenutation of grunt sentences
#define HGRUNT_LIMP_HEALTH				20
#define HGRUNT_DMG_HEADSHOT				( DMG_BULLET | DMG_CLUB )	// damage types that can kill a grunt with a single headshot.
#define HGRUNT_NUM_HEADS				2 // how many grunt heads are there? 
#define HGRUNT_MINIMUM_HEADSHOT_DAMAGE	15 // must do at least this much damage in one shot to head to score a headshot kill
#define HGRUNT_SENTENCE_VOLUME			(float)0.35 // volume of grunt sentences

// raio mínimo livre de obstáculo ao redor do grunt pra ele se arriscar a
// jogar granada — evita granada quicando de volta nele mesmo em espaço
// apertado (atrás de caixa, cantos fechados etc.), ver IsGrenadeSpotSafe()
#define GRUNT_GRENADE_MIN_CLEARANCE	180

#define HGRUNT_9MMAR			1
#define HGRUNT_HANDGRENADE			2
#define HGRUNT_GRENADELAUNCHER		3
#define HGRUNT_SHOTGUN			4

#define HEAD_GROUP					1
#define HEAD_GRUNT					0
#define HEAD_COMMANDER				1
#define HEAD_SHOTGUN				2
#define HEAD_M203					3
#define GUN_GROUP					2
#define GUN_MP5						0
#define GUN_SHOTGUN					1
#define GUN_NONE					2

// lanterna (env_dynlight anexado ao cano da arma)
#define SF_GRUNT_HAS_FLASHLIGHT		4096	// este grunt tem lanterna
#define SF_GRUNT_FLASHLIGHT_ON		8192	// começa ligada (só importa se HAS_FLASHLIGHT também estiver marcado)
#define SF_GRUNT_NO_WANDER			16384	// não vaguear à toa por node quando ocioso (opt-out, ver WanderRandomly)
// RTN: silencia TODA sentença (HG_ALERT/HG_CHECK/HG_CLEAR/HG_ANSWER/HG_GREN/
// HG_MONST/HG_THROW/HG_TAUNT/HG_PAIN/idle), em qualquer estado - inclusive em
// combate. Diferente de SF_MONSTER_GAG (monsters.h, bit 2): aquele já existe
// e é checado em FOkToSpeak(), mas só corta fala FORA de combate (olha
// m_MonsterState != MONSTERSTATE_COMBAT) - continua falando normalmente
// quando engajado. Toda chamada de SENTENCEG_PlayRndSz neste arquivo já
// passa por FOkToSpeak() antes de tocar, então um único check aqui cobre
// tudo - não precisa mexer em cada call site.
#define SF_GRUNT_NO_RADIO			32768

// RTN: coleira territorial - raio em torno do posto (m_vecPostOrigin,
// capturado no Spawn()) dentro do qual o grunt aceita se mover pra perseguir
// o inimigo (combate) ou vaguear (WanderRandomly). Fora disso ele nao sai do
// lugar - continua atirando se tiver alcance/linha de tiro dali mesmo, so
// nao caminha na direcao do inimigo. Ver IsPastLeash() (basemonster.h) e o
// checkpoint unico em schedule.cpp (TASK_GET_PATH_TO_ENEMY/_LKP).
#define HGRUNT_LEASH_RADIUS			750.0f

//=========================================================
// Monster's Anim Events Go Here
//=========================================================
#define		HGRUNT_AE_RELOAD		( 2 )
#define		HGRUNT_AE_KICK			( 3 )
#define		HGRUNT_AE_BURST1		( 4 )
#define		HGRUNT_AE_BURST2		( 5 ) 
#define		HGRUNT_AE_BURST3		( 6 ) 
#define		HGRUNT_AE_GREN_TOSS		( 7 )
#define		HGRUNT_AE_GREN_LAUNCH	( 8 )
#define		HGRUNT_AE_GREN_DROP		( 9 )
#define		HGRUNT_AE_CAUGHT_ENEMY	( 10) // grunt established sight with an enemy (player only) that had previously eluded the squad.
#define		HGRUNT_AE_DROP_GUN		( 11) // grunt (probably dead) is dropping his mp5.

//=========================================================
// monster-specific schedule types
//=========================================================
enum
{
	SCHED_GRUNT_SUPPRESS = LAST_COMMON_SCHEDULE + 1,
	SCHED_GRUNT_ESTABLISH_LINE_OF_FIRE,// move to a location to set up an attack against the enemy. (usually when a friendly is in the way).
	SCHED_GRUNT_COVER_AND_RELOAD,
	SCHED_GRUNT_SWEEP,
	SCHED_GRUNT_FOUND_ENEMY,
	SCHED_GRUNT_REPEL,
	SCHED_GRUNT_REPEL_ATTACK,
	SCHED_GRUNT_REPEL_LAND,
	SCHED_GRUNT_WAIT_FACE_ENEMY,
	SCHED_GRUNT_TAKECOVER_FAILED,// special schedule type that forces analysis of conditions and picks the best possible schedule to recover from this type of failure.
	SCHED_GRUNT_ELOF_FAIL,
	SCHED_GRUNT_DUCK_COVER_WAIT, // abaixar e esperar alguns segundos atrás da cobertura atual
	SCHED_GRUNT_ELOF_BLIND, // fallback do establish-line-of-fire quando não acha node com linha de tiro por perto
};

//=========================================================
// monster-specific tasks
//=========================================================
enum 
{
	TASK_GRUNT_FACE_TOSS_DIR = LAST_COMMON_TASK + 1,
	TASK_GRUNT_SPEAK_SENTENCE,
	TASK_GRUNT_CHECK_FIRE,
};

//=========================================================
// monster-specific conditions
//=========================================================
#define bits_COND_GRUNT_NOFIRE	( bits_COND_SPECIAL1 )

class CHGrunt : public CSquadMonster
{
	DECLARE_CLASS( CHGrunt, CSquadMonster );
public:
	void Spawn( void );
	void Precache( void );
	void SetYawSpeed ( void );
	int  Classify ( void );
	int ISoundMask ( void );
	// RTN: sem isso o "+USE" (e a maozinha de interacao) nunca reage ao
	// grunt, mesmo com "dialog_target" setado - CBaseMonster/CSquadMonster
	// nao declaram nenhuma capacidade de USE (so CTalkMonster/CScientist
	// fazem isso nativamente, ver scientist.h). player.cpp filtra por
	// ObjectCaps() ANTES de chamar Use() (PlayerUse(), linha ~1466) e antes
	// de mandar gmsgCanUse pro cliente (linha ~1921) - sem o bit aqui, os
	// dois gates rejeitam o grunt antes mesmo do hook de dialogo em
	// CBaseMonster::Use() (monsters.cpp) ser alcançado.
	int ObjectCaps( void ) { return CSquadMonster :: ObjectCaps() | FCAP_IMPULSE_USE | FCAP_DISTANCE_USE; }
	void HandleAnimEvent( MonsterEvent_t *pEvent );
	BOOL FCanCheckAttacks ( void );
	BOOL CheckMeleeAttack1 ( float flDot, float flDist );
	BOOL CheckRangeAttack1 ( float flDot, float flDist );
	BOOL CheckRangeAttack2 ( float flDot, float flDist );
	BOOL IsGrenadeSpotSafe ( void ); // false se tem obstáculo perto o bastante da granada quicar de volta
	BOOL WanderRandomly ( void ); // sem patrulha no mapa, escolhe um node aleatório por perto e anda até lá
	bool IsPastLeash( const Vector &vecTarget ) { return ( vecTarget - m_vecPostOrigin ).Length() > HGRUNT_LEASH_RADIUS; }
	void CheckAmmo ( void );
	void SetActivity ( Activity NewActivity );
	void StartTask ( Task_t *pTask );
	void RunTask ( Task_t *pTask );
	void DeathSound( void );
	void PainSound( void );
	void IdleSound ( void );
	Vector GetGunPosition( void );
	void Shoot ( void );
	void Shotgun ( void );
	void PrescheduleThink ( void );
	void GibMonster( void );
	void SpeakSentence( void );

	CBaseEntity *Kick( void );
	Schedule_t *GetSchedule( void );
	Schedule_t *GetScheduleOfType ( int Type );
	void TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType);
	int TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType );
	void Killed( entvars_t *pevAttacker, int iGib );

	// RTN: loot aleatório ao morrer (30% de chance, só em morte normal -
	// ver Killed()). Munição é escolhida pela arma do player na hora da
	// morte; o resto (bateria/painkiller/stimulant) é fixo por peso.
	void DropRandomLoot( entvars_t *pevAttacker );

	// RTN: arma de script do inimigo (FGD "weapon_script", ex. "weapon_m4").
	// O dano do tiro e a municao largada no loot vem da munição primaria
	// dessa arma (ammodesc.txt: MonsterDamage). Vazio = comportamento antigo
	// (dano do skill.cfg). Ver game_dir/devkit/PLANO_BALISTICA_E_IA.md.
	void KeyValue( KeyValueData *pkvd );
	void SetScriptWeapon( string_t iszWeapon );

	int IRelationship ( CBaseEntity *pTarget );

	BOOL FOkToSpeak( void );
	void JustSpoke( void );

	// altura dos olhos muda quando o grunt está agachado atrás de cobertura (ACT_TWITCH)
	Vector EyePosition( void );

	// lanterna anexada ao cano da arma (attachment 0), ver SF_GRUNT_HAS_FLASHLIGHT
	void InitFlashlight( void );
	void RemoveFlashlight( void );

	CUSTOM_SCHEDULES;
	DECLARE_DATADESC();

	// checking the feasibility of a grenade toss is kind of costly, so we do it every couple of seconds,
	// not every server frame.
	float m_flNextGrenadeCheck;
	float m_flNextPainTime;
	float m_flLastEnemySightTime;

	Vector	m_vecTossVelocity;

	BOOL	m_fThrowGrenade;
	BOOL	m_fStanding;
	BOOL	m_fFirstEncounter;// only put on the handsign show in the squad's first encounter.
	int	m_cClipSize;

	int	m_voicePitch;

	int	m_iBrassShell;
	int	m_iShotgunShell;
	int	m_iSentence;

	int	m_iLastFireCheckResult; // resultado do último CheckRangeAttack1: 0-atira de qualquer jeito, 1-só agachado, 2-só em pé

	EHANDLE	m_hFlashlight; // env_dynlight anexado à arma, ver InitFlashlight()
	EHANDLE	m_hFlashlightFill; // omni pequena de preenchimento em volta do grunt

	float	m_flNextWanderTime; // cooldown do WanderRandomly() — tanto pra esperar parado quanto pra tentar de novo se falhou

	Vector	m_vecPostOrigin; // posição de spawn, capturada uma vez no Spawn() - centro da coleira (ver HGRUNT_LEASH_RADIUS/IsPastLeash)

	string_t m_iszWeaponScript;	// FGD "weapon_script" (nome do script da arma)
	string_t m_iszScriptAmmo;	// nome da municao primaria resolvida (p/ loot); vazio = sem script
	int	m_iScriptDamage;	// MonsterDamage da municao resolvida (0 = usa o skill.cfg)

	static const char *pGruntSentences[];
};

enum
{
	HGRUNT_SENT_NONE = -1,
	HGRUNT_SENT_GREN = 0,
	HGRUNT_SENT_ALERT,
	HGRUNT_SENT_MONSTER,
	HGRUNT_SENT_COVER,
	HGRUNT_SENT_THROW,
	HGRUNT_SENT_CHARGE,
	HGRUNT_SENT_TAUNT,
} HGRUNT_SENTENCE_TYPES;

//=========================================================
// DEAD HGRUNT PROP
//=========================================================
class CDeadHGrunt : public CBaseMonster
{
	DECLARE_CLASS( CDeadHGrunt, CBaseMonster );
public:
	void Spawn( void );
	int Classify ( void ) { return CLASS_HUMAN_MILITARY; }

	void KeyValue( KeyValueData *pkvd );

	int m_iPose;// which sequence to display	-- temporary, don't need to save
	static char *m_szPoses[3];
};

//=========================================================
// CHGruntRepel - when triggered, spawns a monster_human_grunt
// repelling down a line.
//=========================================================

class CHGruntRepel : public CBaseMonster
{
	DECLARE_CLASS( CHGruntRepel, CBaseMonster );
public:
	void Spawn( void );
	void Precache( void );
	void Use ( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void KeyValue( KeyValueData *pkvd );	// RTN: "weapon_script", repassado ao grunt criado
	DECLARE_DATADESC();
	int m_iSpriteTexture;	// Don't save, precache
	string_t m_iszWeaponScript;
};
