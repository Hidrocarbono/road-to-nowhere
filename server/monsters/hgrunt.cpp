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

#include "hgrunt.h"
#include "env_beam.h"
#include "nodes.h"
#include "player.h"
#include "weaponscript.h"

LINK_ENTITY_TO_CLASS( monster_human_grunt, CHGrunt );

BEGIN_DATADESC( CHGrunt )
	DEFINE_FIELD( m_flNextGrenadeCheck, FIELD_TIME ),
	DEFINE_FIELD( m_flNextPainTime, FIELD_TIME ),
//	DEFINE_FIELD( m_flLastEnemySightTime, FIELD_TIME ), // don't save, go to zero
	DEFINE_FIELD( m_vecTossVelocity, FIELD_VECTOR ),
	DEFINE_FIELD( m_fThrowGrenade, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_fStanding, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_fFirstEncounter, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_cClipSize, FIELD_INTEGER ),
	DEFINE_FIELD( m_voicePitch, FIELD_INTEGER ),
	DEFINE_FIELD( m_iSentence, FIELD_INTEGER ),
	DEFINE_FIELD( m_hFlashlight, FIELD_EHANDLE ),
	DEFINE_FIELD( m_hFlashlightFill, FIELD_EHANDLE ),
	DEFINE_FIELD( m_flNextWanderTime, FIELD_TIME ),
	DEFINE_FIELD( m_vecPostOrigin, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( m_iszWeaponScript, FIELD_STRING ),
	DEFINE_FIELD( m_iszScriptAmmo, FIELD_STRING ),
	DEFINE_FIELD( m_iScriptDamage, FIELD_INTEGER ),
//	DEFINE_FIELD( m_iLastFireCheckResult, FIELD_INTEGER ), // não salva, é recalculado a cada CheckRangeAttack1
END_DATADESC()

extern DLL_GLOBAL int		g_iSkillLevel;

const char *CHGrunt::pGruntSentences[] = 
{
	"HG_GREN", // grenade scared grunt
	"HG_ALERT", // sees player
	"HG_MONSTER", // sees monster
	"HG_COVER", // running to cover
	"HG_THROW", // about to throw grenade
	"HG_CHARGE",  // running out to get the enemy
	"HG_TAUNT", // say rude things
};

//=========================================================
// Speak Sentence - say your cued up sentence.
//
// Some grunt sentences (take cover and charge) rely on actually
// being able to execute the intended action. It's really lame
// when a grunt says 'COVER ME' and then doesn't move. The problem
// is that the sentences were played when the decision to TRY
// to move to cover was made. Now the sentence is played after 
// we know for sure that there is a valid path. The schedule
// may still fail but in most cases, well after the grunt has 
// started moving.
//=========================================================
void CHGrunt :: SpeakSentence( void )
{
	if ( m_iSentence == HGRUNT_SENT_NONE )
	{
		// no sentence cued up.
		return; 
	}

	if (FOkToSpeak())
	{
		SENTENCEG_PlayRndSz( ENT(pev), pGruntSentences[ m_iSentence ], HGRUNT_SENTENCE_VOLUME, GRUNT_ATTN, 0, m_voicePitch);
		JustSpoke();
	}
}

//=========================================================
// IRelationship - overridden because Alien Grunts are 
// Human Grunt's nemesis.
//=========================================================
int CHGrunt::IRelationship ( CBaseEntity *pTarget )
{
	//LRC- only hate alien grunts if my behaviour hasn't been overridden
	if ( (!m_iClass && FClassnameIs( pTarget->pev, "monster_alien_grunt" ) ) || ( FClassnameIs( pTarget->pev,  "monster_gargantua" ) ) )
	{
		return R_NM;
	}

	return CSquadMonster::IRelationship( pTarget );
}

//=========================================================
// GibMonster - RTN: nao dropa mais arma classica do HL (weapon_shotgun/
// weapon_9mmAR/ammo_ARgrenades) - ver DropRandomLoot()/Killed() abaixo, que
// ja decide o loot (e o bodygroup da arma) ANTES deste gib acontecer.
//=========================================================
void CHGrunt :: GibMonster ( void )
{
	CBaseMonster :: GibMonster();
}

//=========================================================
// ISoundMask - Overidden for human grunts because they 
// hear the DANGER sound that is made by hand grenades and
// other dangerous items.
//=========================================================
int CHGrunt :: ISoundMask ( void )
{
	return	bits_SOUND_WORLD	|
			bits_SOUND_COMBAT	|
			bits_SOUND_PLAYER	|
			bits_SOUND_DANGER;
}

//=========================================================
// someone else is talking - don't speak
//=========================================================
BOOL CHGrunt :: FOkToSpeak( void )
{
	// RTN: "No Use Radio" - diferente de SF_MONSTER_GAG (que só cala fora de
	// combate), isto silencia incondicionalmente, em qualquer estado.
	if ( pev->spawnflags & SF_GRUNT_NO_RADIO )
		return FALSE;

// if someone else is talking, don't speak
	if (gpGlobals->time <= CTalkMonster::g_talkWaitTime)
		return FALSE;

	if ( pev->spawnflags & SF_MONSTER_GAG )
	{
		if ( m_MonsterState != MONSTERSTATE_COMBAT )
		{
			// no talking outside of combat if gagged.
			return FALSE;
		}
	}

	// if player is not in pvs, don't speak
//	if (FNullEnt(FIND_CLIENT_IN_PVS(edict())))
//		return FALSE;
	
	return TRUE;
}

//=========================================================
//=========================================================
void CHGrunt :: JustSpoke( void )
{
	CTalkMonster::g_talkWaitTime = gpGlobals->time + RANDOM_FLOAT(1.5, 2.0);
	m_iSentence = HGRUNT_SENT_NONE;
}

//=========================================================
// InitFlashlight - cria a lanterna (env_dynlight) do grunt, se o
// mapper marcou SF_GRUNT_HAS_FLASHLIGHT.
//
// RTN: antes a luz nascia OMNIDIRECIONAL e gigante. CBaseEntity::Create()
// roda o Spawn() da luz ANTES de qualquer campo poder ser setado, e o
// Spawn() e quem decide o formato: 'scale' 0 = omni, e 'renderamt' (que ele
// divide por 8) entrava como 200 ja depois da divisao, virando raio de
// 1600 no cliente, com sombra, por grunt. Agora os campos sao setados ANTES
// do DispatchSpawn(): e um spot (cone), sem sombra, com alcance proprio.
// A posicao/direcao vem do cliente (MOVETYPE_FOLLOW no grunt), a cada frame,
// e nao mais de um UTIL_SetOrigin a cada pensamento da IA.
//=========================================================
// espelho dos flags de lights.cpp (CDynamicLight) - manter iguais
#define SF_DYNLIGHT_NOSHADOW		2
#define SF_DYNLIGHT_FLARE		8
#define SF_DYNLIGHT_DIEWITHOWNER	16

// ajuste aqui (valores iniciais - calibrar em jogo)
#define GRUNT_FLASHLIGHT_DISTANCE	900.0f	// alcance do feixe
#define GRUNT_FLASHLIGHT_CONE		60.0f	// abertura total do cone, em graus (igual ao padrao do jogador)
// o cliente multiplica a cor da env_dynlight por lightstyle/550 (~0.47 no estilo 0),
// entao o valor nominal precisa ser ~2x o da lanterna do jogador (5.5) pra render igual
#define GRUNT_FLASHLIGHT_BRIGHTNESS	"11.0"
// luz de preenchimento omni em volta do grunt (mesma regra do ~0.47 do cliente;
// "3.0" nominal ~ 1.4 efetivo, bem mais fraca que o feixe). Raio max 2040 (8 bits*8).
#define GRUNT_FLASHLIGHT_FILL_RADIUS	220.0f
#define GRUNT_FLASHLIGHT_FILL_BRIGHTNESS	"3.0"

void CHGrunt :: InitFlashlight( void )
{
	if ( !FBitSet( pev->spawnflags, SF_GRUNT_HAS_FLASHLIGHT ) )
		return;

	CBaseEntity *pLight = CreateEntityByName( "env_dynlight" );
	if ( !pLight )
		return;

	pLight->pev->owner = edict();
	pLight->SetAbsOrigin( pev->origin );
	pLight->SetAbsAngles( Vector( 0, pev->angles.y, 0 ) );
	pLight->pev->rendercolor = Vector( 255, 235, 190 ); // tom quente de lanterna
	pLight->pev->renderamt = GRUNT_FLASHLIGHT_DISTANCE; // o Spawn() divide por 8, o cliente multiplica de volta
	pLight->pev->scale = GRUNT_FLASHLIGHT_CONE;	    // > 0 = spot
	pLight->pev->spawnflags |= SF_DYNLIGHT_NOSHADOW | SF_DYNLIGHT_FLARE | SF_DYNLIGHT_DIEWITHOWNER;
	pLight->pev->iuser1 |= CF_GUNLIGHT;		    // cliente desloca/inclina a luz (rtn_grunt_light_*)

	KeyValueData kvd;
	kvd.szClassName = "env_dynlight";
	kvd.szKeyName = "brightness";
	kvd.szValue = GRUNT_FLASHLIGHT_BRIGHTNESS;
	kvd.fHandled = FALSE;
	pLight->KeyValue( &kvd );

	DispatchSpawn( pLight->edict() );

	// depois do Spawn (que zera o movetype): segue o grunt. No cliente a luz
	// sai da posicao dele (altura dos olhos) e aponta pra onde ele olha.
	pLight->pev->movetype = MOVETYPE_FOLLOW;
	pLight->pev->aiment = edict();

	if ( !FBitSet( pev->spawnflags, SF_GRUNT_FLASHLIGHT_ON ) )
		pLight->Use( this, this, USE_OFF, 0 ); // nasce desligada

	m_hFlashlight = pLight;

	// luz de preenchimento: omni pequena, sem sombra, presa ao grunt - o brilho
	// difuso que uma lanterna espalha em volta de quem a segura. Sem ela o corpo
	// do grunt fica no escuro total (o feixe so ilumina o que esta a frente).
	// So existe se a lanterna nasce ligada (nao ha liga/desliga em jogo).
	if ( FBitSet( pev->spawnflags, SF_GRUNT_FLASHLIGHT_ON ) )
	{
		CBaseEntity *pFill = CreateEntityByName( "env_dynlight" );
		if ( pFill )
		{
			pFill->pev->owner = edict();
			pFill->SetAbsOrigin( pev->origin );
			pFill->SetAbsAngles( Vector( 0, pev->angles.y, 0 ) );
			pFill->pev->rendercolor = Vector( 255, 235, 190 );
			pFill->pev->renderamt = GRUNT_FLASHLIGHT_FILL_RADIUS;	// scale 0 = omni
			pFill->pev->scale = 0;
			pFill->pev->spawnflags |= SF_DYNLIGHT_NOSHADOW | SF_DYNLIGHT_DIEWITHOWNER;

			KeyValueData kvdFill;
			kvdFill.szClassName = "env_dynlight";
			kvdFill.szKeyName = "brightness";
			kvdFill.szValue = GRUNT_FLASHLIGHT_FILL_BRIGHTNESS;
			kvdFill.fHandled = FALSE;
			pFill->KeyValue( &kvdFill );

			DispatchSpawn( pFill->edict() );
			pFill->pev->movetype = MOVETYPE_FOLLOW;
			pFill->pev->aiment = edict();
			m_hFlashlightFill = pFill;
		}
	}

	// diagnostico (console): ajuda a rastrear sumico de grunt/luz em mapa novo
	ALERT( at_console, "InitFlashlight: grunt ent %d \"%s\" em %.0f %.0f %.0f (flags %d) -> luz ent %d\n",
		ENTINDEX( edict() ), STRING( pev->targetname ), pev->origin.x, pev->origin.y, pev->origin.z,
		pev->spawnflags, ENTINDEX( pLight->edict() ));
}

//=========================================================
// RemoveFlashlight - apaga a lanterna de vez (morte/remocao).
//=========================================================
void CHGrunt :: RemoveFlashlight( void )
{
	if ( m_hFlashlight == NULL && m_hFlashlightFill == NULL )
		return;

	if ( m_hFlashlight == NULL )
	{
		CBaseEntity *pF = m_hFlashlightFill;
		if ( pF ) { if ( pF->pev->enemy ) UTIL_Remove( CBaseEntity::Instance( pF->pev->enemy )); pF->pev->effects |= EF_NODRAW; UTIL_Remove( pF ); }
		m_hFlashlightFill = NULL;
		return;
	}

	CBaseEntity *pLight = m_hFlashlight;

	ALERT( at_console, "RemoveFlashlight: grunt ent %d \"%s\" (luz ent %d)\n",
		ENTINDEX( edict() ), STRING( pev->targetname ), ENTINDEX( pLight->edict() ));

	// o ponto auxiliar de PVS do spot (info_target criado no Spawn da luz)
	// nao some junto com ela
	if ( pLight->pev->enemy )
		UTIL_Remove( CBaseEntity::Instance( pLight->pev->enemy ));

	// EF_NODRAW some com a luz no cliente ja no proximo pacote, sem
	// esperar a entidade ser liberada
	pLight->pev->effects |= EF_NODRAW;
	UTIL_Remove( pLight );
	m_hFlashlight = NULL;

	if ( m_hFlashlightFill != NULL )
	{
		CBaseEntity *pFill = m_hFlashlightFill;
		if ( pFill->pev->enemy )
			UTIL_Remove( CBaseEntity::Instance( pFill->pev->enemy ));
		pFill->pev->effects |= EF_NODRAW;
		UTIL_Remove( pFill );
		m_hFlashlightFill = NULL;
	}
}

//=========================================================
// Loot aleatório (ver DropRandomLoot logo abaixo)
//=========================================================
#define HGRUNT_LOOT_DROP_CHANCE		0.30f	// 30% de chance de soltar algo

enum
{
	HGRUNT_LOOT_AMMO = 0,
	HGRUNT_LOOT_BATTERY,
	HGRUNT_LOOT_PAINKILLER,
	HGRUNT_LOOT_STIMULANT,
};

struct HGruntLootEntry_t
{
	int iType;
	int iWeight;
};

// pesos somam 100 só pra ler como porcentagem relativa entre si - a chance
// de dropar ALGUMA coisa é o HGRUNT_LOOT_DROP_CHANCE acima, independente.
static const HGruntLootEntry_t g_HGruntLootTable[] =
{
	{ HGRUNT_LOOT_AMMO,        50 },
	{ HGRUNT_LOOT_BATTERY,     25 },
	{ HGRUNT_LOOT_PAINKILLER,  15 },
	{ HGRUNT_LOOT_STIMULANT,   10 },
};

static int HGrunt_PickWeightedLootType( void )
{
	int iTotalWeight = 0;
	for ( int i = 0; i < ARRAYSIZE( g_HGruntLootTable ); i++ )
		iTotalWeight += g_HGruntLootTable[i].iWeight;

	int iRoll = RANDOM_LONG( 0, iTotalWeight - 1 );
	int iAccum = 0;

	for ( int i = 0; i < ARRAYSIZE( g_HGruntLootTable ); i++ )
	{
		iAccum += g_HGruntLootTable[i].iWeight;
		if ( iRoll < iAccum )
			return g_HGruntLootTable[i].iType;
	}
	return g_HGruntLootTable[ ARRAYSIZE( g_HGruntLootTable ) - 1 ].iType; // não deveria chegar aqui
}

// RTN: descobre a munição certa a partir da arma que o player estava
// usando na hora da morte (pszAmmo1() já funciona certinho pra armas de
// script também - mp5.cpp/CMP5WeaponContext reporta o primary_ammo do
// próprio ammodesc.txt). Fallback genérico (decisão do usuário) pra
// qualquer coisa não mapeada: granada de mão, satchel, trip mine, snarks,
// hornet gun, ou um tipo de munição de script novo que a gente ainda não
// conhece aqui.
static const char *HGrunt_AmmoClassnameForKiller( entvars_t *pevAttacker )
{
	const char *pszAmmoName = NULL;

	if ( pevAttacker )
	{
		CBaseEntity *pAttacker = CBaseEntity::Instance( pevAttacker );
		if ( pAttacker && pAttacker->IsPlayer() )
		{
			CBasePlayer *pPlayer = (CBasePlayer *)pAttacker;
			if ( pPlayer->m_pActiveItem )
				pszAmmoName = pPlayer->m_pActiveItem->pszAmmo1();
		}
	}

	if ( pszAmmoName )
	{
		if ( FStrEq( pszAmmoName, "357" ) )		return "ammo_357";
		if ( FStrEq( pszAmmoName, "buckshot" ) )	return "ammo_buckshot";
		if ( FStrEq( pszAmmoName, "rockets" ) )	return "ammo_rpgclip";
		if ( FStrEq( pszAmmoName, "uranium" ) )	return "ammo_gaussclip";
		if ( FStrEq( pszAmmoName, "bolts" ) )		return "ammo_crossbow";
		if ( FStrEq( pszAmmoName, "ARgrenades" ) )	return "ammo_mp5grenades";
		if ( FStrEq( pszAmmoName, "9mm" ) )		return "ammo_9mmclip";
		// RTN: tipos das armas de script (game_dir/scripts/weapons/*.txt +
		// ammodesc.txt) - faltavam aqui desde que o sistema de script foi
		// introduzido, entao matar um hgrunt com M4A3/Parafal/APS/RPK/VSS-
		// Groza/MP5 sempre caia no fallback generico "ammo_9mmclip" no fim
		// desta funcao, mesmo a arma sendo outro calibre.
		if ( FStrEq( pszAmmoName, "5.56" ) )		return "ammo_m16";		// M4A3
		if ( FStrEq( pszAmmoName, "7.62" ) )		return "ammo_ak74";	// Parafal
		if ( FStrEq( pszAmmoName, "5.45" ) )		return "ammo_aks";
		if ( FStrEq( pszAmmoName, "9x39" ) )		return "ammo_vss";		// VSS e Groza usam o mesmo tipo
		if ( FStrEq( pszAmmoName, "aps" ) )		return "ammo_aps";
		if ( FStrEq( pszAmmoName, "mp5" ) )		return "ammo_mp5";
		if ( FStrEq( pszAmmoName, "rpk" ) )		return "ammo_rpk";
		if ( FStrEq( pszAmmoName, "tt33" ) )		return "ammo_tt33";
	}

	return "ammo_9mmclip"; // genérico - sem arma identificada ou tipo desconhecido
}

//=========================================================
// RTN: arma de script do inimigo. KeyValue "weapon_script" + resolucao
// arma -> municao primaria -> MonsterDamage (ammodesc.txt).
//=========================================================
void CHGrunt :: KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "weapon_script" ) )
	{
		m_iszWeaponScript = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
		BaseClass::KeyValue( pkvd );
}

void CHGrunt :: SetScriptWeapon( string_t iszWeapon )
{
	m_iszWeaponScript = iszWeapon;
	m_iszScriptAmmo = iStringNull;
	m_iScriptDamage = 0;

	if ( FStringNull( iszWeapon ) || !STRING( iszWeapon )[0] )
		return;

	weaponinfo_t *pWeapon = WeaponScript_FindWeaponByName( STRING( iszWeapon ) );
	if ( !pWeapon )
	{
		ALERT( at_console, "monster_human_grunt: weapon_script \"%s\" nao encontrado, usando dano do skill.cfg\n", STRING( iszWeapon ) );
		return;
	}

	ammoinfo_t *pAmmo = WeaponScript_FindAmmo( pWeapon->primary_ammo );
	if ( !pAmmo || pAmmo->MonsterDamage <= 0 )
	{
		ALERT( at_console, "monster_human_grunt: arma \"%s\" sem municao/MonsterDamage valido (\"%s\"), usando dano do skill.cfg\n", STRING( iszWeapon ), pWeapon->primary_ammo );
		return;
	}

	m_iszScriptAmmo = ALLOC_STRING( pAmmo->name );
	m_iScriptDamage = pAmmo->MonsterDamage;
}

// Pickup de municao (ammodesc.txt) que entrega o tipo dado; entre varios
// (ex.: ammo_m16 e ammo_m16box) prefere o de menor quantidade.
static const char *HGrunt_AmmoClassnameForAmmoType( const char *pszAmmoType )
{
	const ammopickup_t *pBest = NULL;

	for ( int i = 0; i < gNumAmmoPickups; i++ )
	{
		if ( stricmp( gAmmoPickups[i].type, pszAmmoType ) )
			continue;

		if ( !pBest || gAmmoPickups[i].count < pBest->count )
			pBest = &gAmmoPickups[i];
	}

	return pBest ? pBest->classname : NULL;
}

//=========================================================
// DropRandomLoot - solta um item aleatório no chão quando o grunt morre
// (30% de chance, só chamado em morte normal - ver Killed()).
//=========================================================
void CHGrunt :: DropRandomLoot( entvars_t *pevAttacker )
{
	if ( RANDOM_FLOAT( 0.0f, 1.0f ) > HGRUNT_LOOT_DROP_CHANCE )
		return;

	// RTN: corpo espremido contra parede/quina? Cancela o drop em vez de
	// arriscar o item nascer preso dentro de geometria sólida (impossível
	// de pegar). human_hull é o mesmo teste de espaço usado pelo node
	// graph (server/nodes.cpp) pra validar se cabe alguém ali.
	TraceResult tr;
	UTIL_TraceHull( Center(), Center(), ignore_monsters, human_hull, ENT( pev ), &tr );
	if ( tr.fStartSolid )
		return;

	const char *pszClassname = "ammo_9mmclip";
	int iLootType = HGrunt_PickWeightedLootType();

	switch ( iLootType )
	{
	case HGRUNT_LOOT_AMMO:
		// RTN: com weapon_script, larga a municao DO PROPRIO inimigo (estilo
		// Tarkov); sem script (ou sem pickup p/ o tipo), cai no comportamento
		// antigo: municao da arma do jogador que o matou.
		pszClassname = NULL;
		if ( !FStringNull( m_iszScriptAmmo ) )
			pszClassname = HGrunt_AmmoClassnameForAmmoType( STRING( m_iszScriptAmmo ) );
		if ( !pszClassname )
			pszClassname = HGrunt_AmmoClassnameForKiller( pevAttacker );
		break;
	case HGRUNT_LOOT_BATTERY:
		pszClassname = "item_armorplate";	// RTN: placa de colete (item_battery agora e energia)
		break;
	case HGRUNT_LOOT_PAINKILLER:
		pszClassname = "item_painkiller";
		break;
	case HGRUNT_LOOT_STIMULANT:
		pszClassname = "item_stimulant";
		break;
	}

	CBaseEntity::Create( (char *)pszClassname, GetAbsOrigin(), GetAbsAngles() );

	// RTN: so troca pro corpo sem arma na mao quando o sorteio foi MUNICAO -
	// nos outros resultados (bateria/painkiller/estimulante) e nos 70% que nao
	// dropam nada, o cadaver fica com a arma visivel. Da variedade visual
	// (uns corpos armados, outros nao) e funciona como pista indireta pro
	// jogador: corpo desarmado = "a municao dele foi usada", por assim dizer.
	// SF_MONSTER_NO_WPN_DROP continua sendo respeitado - mapper que marcar
	// essa flag garante o corpo sempre armado, nao importa o sorteio.
	if ( iLootType == HGRUNT_LOOT_AMMO && !( pev->spawnflags & SF_MONSTER_NO_WPN_DROP ))
		SetBodygroup( GUN_GROUP, GUN_NONE );
}

//=========================================================
// Killed - garante que a lanterna não fica órfã boiando no
// ar quando o grunt morre, e solta loot aleatório.
//=========================================================
void CHGrunt :: Killed( entvars_t *pevAttacker, int iGib )
{
	RemoveFlashlight();

	// RTN: loot só em morte "normal" - explosão (GIB_ALWAYS, granada/RPG)
	// não deixa nada pra trás, por decisão do usuário. Chamado ANTES do
	// BaseClass::Killed() porque precisamos da origin/angles do grunt
	// ainda válidos (o corpo pode começar a sumir/fadear logo em seguida).
	if ( iGib != GIB_ALWAYS )
		DropRandomLoot( pevAttacker );

	BaseClass::Killed( pevAttacker, iGib );
}

//=========================================================
// PrescheduleThink - this function runs after conditions
// are collected and before scheduling code is run.
//=========================================================
void CHGrunt :: PrescheduleThink ( void )
{
	if ( m_hFlashlight != NULL )
	{
		// posicao: o cliente segue o grunt (MOVETYPE_FOLLOW). Aqui so o
		// angulo do lado do servidor, que a luz usa pra posicionar o ponto
		// auxiliar de PVS do feixe.
		m_hFlashlight->pev->angles = Vector( 0, pev->angles.y, 0 );
	}

	if ( InSquad() && m_hEnemy != NULL )
	{
		if ( HasConditions ( bits_COND_SEE_ENEMY ) )
		{
			// update the squad's last enemy sighting time.
			MySquadLeader()->m_flLastEnemySightTime = gpGlobals->time;
		}
		else
		{
			if ( gpGlobals->time - MySquadLeader()->m_flLastEnemySightTime > 5 )
			{
				// been a while since we've seen the enemy
				MySquadLeader()->m_fEnemyEluded = TRUE;
			}
		}
	}
}

//=========================================================
// FCanCheckAttacks - this is overridden for human grunts
// because they can throw/shoot grenades when they can't see their
// target and the base class doesn't check attacks if the monster
// cannot see its enemy.
//
// !!!BUGBUG - this gets called before a 3-round burst is fired
// which means that a friendly can still be hit with up to 2 rounds. 
// ALSO, grenades will not be tossed if there is a friendly in front,
// this is a bad bug. Friendly machine gun fire avoidance
// will unecessarily prevent the throwing of a grenade as well.
//=========================================================
BOOL CHGrunt :: FCanCheckAttacks ( void )
{
	if ( !HasConditions( bits_COND_ENEMY_TOOFAR ) )
	{
		return TRUE;
	}
	else
	{
		return FALSE;
	}
}


//=========================================================
// CheckMeleeAttack1
//=========================================================
BOOL CHGrunt :: CheckMeleeAttack1 ( float flDot, float flDist )
{
	CBaseMonster *pEnemy;

	if ( m_hEnemy != NULL )
	{
		pEnemy = m_hEnemy->MyMonsterPointer();

		if ( !pEnemy )
		{
			return FALSE;
		}
	}

	if ( flDist <= 64 && flDot >= 0.7	&& 
		 pEnemy->Classify() != CLASS_ALIEN_BIOWEAPON &&
		 pEnemy->Classify() != CLASS_PLAYER_BIOWEAPON )
	{
		return TRUE;
	}
	return FALSE;
}

//=========================================================
// CheckRangeAttack1 - overridden for HGrunt, cause 
// FCanCheckAttacks() doesn't disqualify all attacks based
// on whether or not the enemy is occluded because unlike
// the base class, the HGrunt can attack when the enemy is
// occluded (throw grenade over wall, etc). We must 
// disqualify the machine gun attack if the enemy is occluded.
//=========================================================
BOOL CHGrunt :: CheckRangeAttack1 ( float flDot, float flDist )
{
	if ( !HasConditions( bits_COND_ENEMY_OCCLUDED ) && flDist <= 2048 && flDot >= 0.5 && NoFriendlyFire() )
	{
		TraceResult	tr;

		if ( !m_hEnemy->IsPlayer() && flDist <= 64 )
		{
			// kick nonclients, but don't shoot at them.
			return FALSE;
		}

		// testa a posição de tiro agachado e em pé, pra saber de qual delas
		// (ou das duas) dá pra atirar sem a bala bater em cobertura no meio
		// do caminho — assim o grunt sabe se pode ficar atrás de uma
		// cobertura baixa (barril, caixa) em vez de sempre atirar em pé.
		BOOL savedStanding = m_fStanding;

		m_fStanding = FALSE;
		Vector vecSrc = GetGunPosition();
		UTIL_TraceLine( vecSrc, m_hEnemy->BodyTarget(vecSrc), ignore_monsters, ignore_glass, ENT(pev), &tr);

		if ( tr.flFraction == 1.0 && !pev->gaitsequence ) // não dá pra atirar agachado enquanto anda
		{
			// dá pra atirar agachado; agora testa se em pé também dá
			m_fStanding = TRUE;
			vecSrc = GetGunPosition();
			UTIL_TraceLine( vecSrc, m_hEnemy->BodyTarget(vecSrc), ignore_monsters, ignore_glass, ENT(pev), &tr);
			m_fStanding = savedStanding;

			m_iLastFireCheckResult = ( tr.flFraction == 1.0 ) ? 0 : 1; // 0-atira como quiser, 1-só agachado

			return TRUE;
		}
		else
		{
			// não dá pra atirar agachado (cobertura ou inimigo atrás de algo baixo, ou o grunt está andando)
			m_fStanding = TRUE;
			vecSrc = GetGunPosition();
			UTIL_TraceLine( vecSrc, m_hEnemy->BodyTarget(vecSrc), ignore_monsters, ignore_glass, ENT(pev), &tr);
			m_fStanding = savedStanding;

			if ( tr.flFraction == 1.0 )
			{
				m_iLastFireCheckResult = 2; // só em pé
				return TRUE;
			}

			m_iLastFireCheckResult = 0;
			return FALSE; // não dá pra atirar de jeito nenhum
		}
	}

	return FALSE;
}

//=========================================================
// IsGrenadeSpotSafe - varre algumas direções ao redor da posição
// atual do grunt procurando obstáculo perto o bastante pra granada
// quicar de volta nele mesmo (caixa, muro baixo, canto fechado).
// Só importa pra granada de mão (ShootTimed, tem ricochete de verdade)
// — a lançada pelo M203 (ShootContact) explode no primeiro toque, não
// quica, então não precisa dessa checagem.
//=========================================================
BOOL CHGrunt :: IsGrenadeSpotSafe ( void )
{
	Vector vecOrigin = GetGunPosition();
	TraceResult tr;

	const int NUM_DIRECTIONS = 8;
	for ( int i = 0; i < NUM_DIRECTIONS; i++ )
	{
		float flYaw = DEG2RAD( i * ( 360.0f / NUM_DIRECTIONS ) );
		Vector vecDir( cos( flYaw ), sin( flYaw ), 0 );

		UTIL_TraceLine( vecOrigin, vecOrigin + vecDir * GRUNT_GRENADE_MIN_CLEARANCE, ignore_monsters, ignore_glass, ENT(pev), &tr );

		if ( tr.flFraction < 1.0 )
			return FALSE; // tem parede/caixa/obstáculo perto demais
	}

	return TRUE;
}

//=========================================================
// WanderRandomly - sem patrulha configurada no mapa (pev->target
// vazio), escolhe um node alcançável qualquer por perto e manda o
// grunt andar até lá, em vez de ficar parado que nem estátua o tempo
// todo em que não tem inimigo. Ver SF_GRUNT_NO_WANDER pra desligar
// isso num grunt específico (ex.: sentinela que deve ficar fixo).
//=========================================================
BOOL CHGrunt :: WanderRandomly ( void )
{
	if ( gpGlobals->time < m_flNextWanderTime )
		return FALSE; // ainda no tempo de espera antes do próximo destino

	if ( !WorldGraph.m_fGraphPresent || !WorldGraph.m_fGraphPointersSet )
	{
		m_flNextWanderTime = gpGlobals->time + 5; // sem node graph nesse mapa, não insiste toda hora
		return FALSE;
	}

	int iMyNode = WorldGraph.FindNearestNode( GetAbsOrigin(), this );
	if ( iMyNode == NO_NODE || WorldGraph.m_cNodes <= 1 )
		return FALSE;

	int iMyHullIndex = WorldGraph.HullIndex( this );

	// tenta alguns nodes sorteados até achar um que tenha rota válida
	for ( int tries = 0; tries < 5; tries++ )
	{
		int iCandidate = RANDOM_LONG( 0, WorldGraph.m_cNodes - 1 );
		if ( iCandidate == iMyNode )
			continue;

		// RTN: mesma coleira do combate (HGRUNT_LEASH_RADIUS) - não deixa o
		// wander ocioso ir sortear destino do outro lado do mapa, longe do
		// posto. Sem isso o grunt podia já estar longe antes mesmo de ver
		// o jogador.
		if ( IsPastLeash( WorldGraph.Node( iCandidate ).m_vecOrigin ) )
			continue;

		float flPathLength = WorldGraph.PathLength( iMyNode, iCandidate, iMyHullIndex, m_afCapability );
		if ( flPathLength <= 0 )
			continue; // sem rota até esse node

		if ( MoveToLocation( ACT_WALK, 0, WorldGraph.Node( iCandidate ).m_vecOrigin ) )
		{
			// só escolhe o próximo destino depois de chegar e esperar um pouco parado
			m_flNextWanderTime = gpGlobals->time + RANDOM_FLOAT( 8, 20 );
			return TRUE;
		}
	}

	m_flNextWanderTime = gpGlobals->time + 3; // não achou nada bom agora, tenta de novo daqui a pouco
	return FALSE;
}

//=========================================================
// CheckRangeAttack2 - this checks the Grunt's grenade
// attack.
//=========================================================
BOOL CHGrunt :: CheckRangeAttack2 ( float flDot, float flDist )
{
	if( !HasWeapon( HGRUNT_HANDGRENADE ) && !HasWeapon( HGRUNT_GRENADELAUNCHER ))
	{
		return FALSE;
	}

	// granada de mão quica; só arrisca se não tiver nada perto o bastante
	// pra ela voltar. O M203 (contact, sem munição de mão) fica de fora
	// dessa checagem porque explode na hora que toca em algo.
	if ( HasWeapon( HGRUNT_HANDGRENADE ) && !IsGrenadeSpotSafe() )
	{
		m_flNextGrenadeCheck = gpGlobals->time + 1;
		m_fThrowGrenade = FALSE;
		return m_fThrowGrenade;
	}

	// if the grunt isn't moving, it's ok to check.
	if ( m_flGroundSpeed != 0 )
	{
		m_fThrowGrenade = FALSE;
		return m_fThrowGrenade;
	}

	// assume things haven't changed too much since last time
	if (gpGlobals->time < m_flNextGrenadeCheck )
	{
		return m_fThrowGrenade;
	}

	if ( !FBitSet ( m_hEnemy->pev->flags, FL_ONGROUND ) && m_hEnemy->pev->waterlevel == 0 && m_vecEnemyLKP.z > pev->absmax.z  )
	{
		//!!!BUGBUG - we should make this check movetype and make sure it isn't FLY? Players who jump a lot are unlikely to 
		// be grenaded.
		// don't throw grenades at anything that isn't on the ground!
		m_fThrowGrenade = FALSE;
		return m_fThrowGrenade;
	}
	
	Vector vecTarget;

	if( HasWeapon( HGRUNT_HANDGRENADE ))
	{
		// find feet
		if (RANDOM_LONG(0,1))
		{
			// magically know where they are
			vecTarget = Vector( m_hEnemy->GetAbsOrigin().x, m_hEnemy->GetAbsOrigin().y, m_hEnemy->pev->absmin.z );
		}
		else
		{
			// toss it to where you last saw them
			vecTarget = m_vecEnemyLKP;
		}
		// vecTarget = m_vecEnemyLKP + (m_hEnemy->BodyTarget( GetAbsOrigin() ) - m_hEnemy->GetAbsOrigin());
		// estimate position
		// vecTarget = vecTarget + m_hEnemy->GetAbsVelocity() * 2;
	}
	else
	{
		// find target
		// vecTarget = m_hEnemy->BodyTarget( GetAbsOrigin() );
		vecTarget = m_vecEnemyLKP + (m_hEnemy->BodyTarget( GetAbsOrigin() ) - m_hEnemy->GetAbsOrigin());
		// estimate position
		if (HasConditions( bits_COND_SEE_ENEMY))
			vecTarget = vecTarget + ((vecTarget - GetAbsOrigin()).Length() / gSkillData.hgruntGrenadeSpeed) * m_hEnemy->GetAbsVelocity();
	}

	// are any of my squad members near the intended grenade impact area?
	if ( InSquad() )
	{
		if (SquadMemberInRange( vecTarget, 256 ))
		{
			// crap, I might blow my own guy up. Don't throw a grenade and don't check again for a while.
			m_flNextGrenadeCheck = gpGlobals->time + 1; // one full second.
			m_fThrowGrenade = FALSE;
		}
	}
	
	if ( ( vecTarget - GetAbsOrigin() ).Length2D() <= 256 )
	{
		// crap, I don't want to blow myself up
		m_flNextGrenadeCheck = gpGlobals->time + 1; // one full second.
		m_fThrowGrenade = FALSE;
		return m_fThrowGrenade;
	}

		
	if( HasWeapon( HGRUNT_HANDGRENADE ))
	{
		Vector vecToss = VecCheckToss( pev, GetGunPosition(), vecTarget, 0.5 );

		if ( vecToss != g_vecZero )
		{
			m_vecTossVelocity = vecToss;

			// throw a hand grenade
			m_fThrowGrenade = TRUE;
			// don't check again for a while.
			m_flNextGrenadeCheck = gpGlobals->time; // 1/3 second.
		}
		else
		{
			// don't throw
			m_fThrowGrenade = FALSE;
			// don't check again for a while.
			m_flNextGrenadeCheck = gpGlobals->time + 1; // one full second.
		}
	}
	else
	{
		Vector vecToss = VecCheckThrow( pev, GetGunPosition(), vecTarget, gSkillData.hgruntGrenadeSpeed, 0.5 );

		if ( vecToss != g_vecZero )
		{
			m_vecTossVelocity = vecToss;

			// throw a hand grenade
			m_fThrowGrenade = TRUE;
			// don't check again for a while.
			m_flNextGrenadeCheck = gpGlobals->time + 0.3; // 1/3 second.
		}
		else
		{
			// don't throw
			m_fThrowGrenade = FALSE;
			// don't check again for a while.
			m_flNextGrenadeCheck = gpGlobals->time + 1; // one full second.
		}
	}

	

	return m_fThrowGrenade;
}


//=========================================================
// TraceAttack - make sure we're not taking it in the helmet
//=========================================================
void CHGrunt :: TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType)
{
	BOOL bHelmetRicochet = FALSE;

	// check for helmet shot
	if (ptr->iHitgroup == 11)
	{
		// make sure we're wearing one
		if (GetBodygroup( 1 ) == HEAD_GRUNT && (bitsDamageType & (DMG_BULLET | DMG_SLASH | DMG_BLAST | DMG_CLUB)))
		{
			// absorb damage
			flDamage -= 20;
			if (flDamage <= 0)
			{
				UTIL_Ricochet( ptr->vecEndPos, 1.0 );
				flDamage = 0.01;
				bHelmetRicochet = TRUE;
			}
		}
		// it's head shot anyways
		ptr->iHitgroup = HITGROUP_HEAD;
	}

	// RTN: headshot é sempre letal, não importa a arma nem a vida restante -
	// exceto quando o capacete absorveu o tiro por completo (ricochete acima,
	// flDamage virou só 0.01 de "susto"). Do contrário o capacete não
	// protegeria nada, contradizendo o próprio propósito dele.
	if ( !bHelmetRicochet && ptr->iHitgroup == HITGROUP_HEAD && flDamage > 0.0f && flDamage < pev->health + 1 )
		flDamage = pev->health + 1;

	CSquadMonster::TraceAttack( pevAttacker, flDamage, vecDir, ptr, bitsDamageType );
}


//=========================================================
// TakeDamage - overridden for the grunt because the grunt
// needs to forget that he is in cover if he's hurt. (Obviously
// not in a safe place anymore).
//=========================================================
int CHGrunt :: TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType )
{
	Forget( bits_MEMORY_INCOVER );

	return CSquadMonster :: TakeDamage ( pevInflictor, pevAttacker, flDamage, bitsDamageType );
}

//=========================================================
// SetYawSpeed - allows each sequence to have a different
// turn rate associated with it.
//=========================================================
void CHGrunt :: SetYawSpeed ( void )
{
	int ys;

	switch ( m_Activity )
	{
	case ACT_IDLE:	
		ys = 150;		
		break;
	case ACT_RUN:	
		ys = 150;	
		break;
	case ACT_WALK:	
		ys = 180;		
		break;
	case ACT_RANGE_ATTACK1:	
		ys = 120;	
		break;
	case ACT_RANGE_ATTACK2:	
		ys = 120;	
		break;
	case ACT_MELEE_ATTACK1:	
		ys = 120;	
		break;
	case ACT_MELEE_ATTACK2:	
		ys = 120;	
		break;
	case ACT_TURN_LEFT:
	case ACT_TURN_RIGHT:	
		ys = 180;
		break;
	case ACT_GLIDE:
	case ACT_FLY:
		ys = 30;
		break;
	default:
		ys = 90;
		break;
	}

	pev->yaw_speed = ys;
}

void CHGrunt :: IdleSound( void )
{
	if (FOkToSpeak() && (g_fGruntQuestion || RANDOM_LONG(0,1)))
	{
		if (!g_fGruntQuestion)
		{
			// ask question or make statement
			switch (RANDOM_LONG(0,2))
			{
			case 0: // check in
				SENTENCEG_PlayRndSz(ENT(pev), "HG_CHECK", HGRUNT_SENTENCE_VOLUME, ATTN_NORM, 0, m_voicePitch);
				g_fGruntQuestion = 1;
				break;
			case 1: // question
				SENTENCEG_PlayRndSz(ENT(pev), "HG_QUEST", HGRUNT_SENTENCE_VOLUME, ATTN_NORM, 0, m_voicePitch);
				g_fGruntQuestion = 2;
				break;
			case 2: // statement
				SENTENCEG_PlayRndSz(ENT(pev), "HG_IDLE", HGRUNT_SENTENCE_VOLUME, ATTN_NORM, 0, m_voicePitch);
				break;
			}
		}
		else
		{
			switch (g_fGruntQuestion)
			{
			case 1: // check in
				SENTENCEG_PlayRndSz(ENT(pev), "HG_CLEAR", HGRUNT_SENTENCE_VOLUME, ATTN_NORM, 0, m_voicePitch);
				break;
			case 2: // question 
				SENTENCEG_PlayRndSz(ENT(pev), "HG_ANSWER", HGRUNT_SENTENCE_VOLUME, ATTN_NORM, 0, m_voicePitch);
				break;
			}
			g_fGruntQuestion = 0;
		}
		JustSpoke();
	}
}

//=========================================================
// CheckAmmo - overridden for the grunt because he actually
// uses ammo! (base class doesn't)
//=========================================================
void CHGrunt :: CheckAmmo ( void )
{
	if ( m_cAmmoLoaded <= 0 )
	{
		SetConditions(bits_COND_NO_AMMO_LOADED);
	}
}

//=========================================================
// Classify - indicates this monster's place in the 
// relationship table.
//=========================================================
int	CHGrunt :: Classify ( void )
{
	return m_iClass ? m_iClass : CLASS_HUMAN_MILITARY;
}

//=========================================================
//=========================================================
CBaseEntity *CHGrunt :: Kick( void )
{
	TraceResult tr;

	UTIL_MakeVectors( GetAbsAngles() );
	Vector vecStart = GetAbsOrigin();
	vecStart.z += pev->size.z * 0.5;
	Vector vecEnd = vecStart + (gpGlobals->v_forward * 70);

	UTIL_TraceHull( vecStart, vecEnd, dont_ignore_monsters, head_hull, ENT(pev), &tr );
	
	if ( tr.pHit )
	{
		CBaseEntity *pEntity = CBaseEntity::Instance( tr.pHit );
		return pEntity;
	}

	return NULL;
}

//=========================================================
// GetGunPosition	return the end of the barrel
//=========================================================
Vector CHGrunt :: GetGunPosition( )
{
	if (m_fStanding )
	{
		return GetAbsOrigin() + Vector( 0, 0, 60 );
	}
	else
	{
		// mais baixo que o padrão antigo (48) de propósito: impede o grunt de
		// atirar por cima de cobertura baixa (barril, caixa) enquanto agachado
		return GetAbsOrigin() + Vector( 0, 0, 40 );
	}
}

//=========================================================
// EyePosition - overridden porque a altura dos olhos muda
// quando o grunt está agachado atrás de cobertura (ACT_TWITCH)
//=========================================================
Vector CHGrunt :: EyePosition( void )
{
	if ( m_Activity == ACT_TWITCH )
		return GetAbsOrigin() + Vector( 0, 0, 36 );

	return BaseClass::EyePosition();
}

//=========================================================
// Shoot
//=========================================================
void CHGrunt :: Shoot ( void )
{
	if (m_hEnemy == NULL)
	{
		return;
	}

	Vector vecShootOrigin = GetGunPosition();
	Vector vecShootDir = ShootAtEnemy( vecShootOrigin );

	UTIL_MakeVectors ( GetAbsAngles() );

	Vector	vecShellVelocity = gpGlobals->v_right * RANDOM_FLOAT(40,90) + gpGlobals->v_up * RANDOM_FLOAT(75,200) + gpGlobals->v_forward * RANDOM_FLOAT(-40, 40);
	EjectBrass ( vecShootOrigin - vecShootDir * 24, vecShellVelocity, GetAbsAngles().y, m_iBrassShell, TE_BOUNCE_SHELL);

	// RTN: falloff de precisao por distancia (debate "combate a longa
	// distancia com hgrunts" - contraparte do lado inimigo das mudancas de
	// dispersao do jogador em game_shared/weapons/mp5.cpp). Perto, cone
	// vanilla (VECTOR_CONE_10DEGREES); de RTN_ACCURACY_FALLOFF_START ate
	// RTN_ACCURACY_FALLOFF_END (o teto de engajamento de CheckRangeAttack1),
	// o cone alarga linearmente ate o dobro - sem isso o grunt acerta tao
	// bem a 2048u quanto a 200u, tornando o combate aberto uma corrida pra
	// ver quem acerta primeiro em vez de um troca-tiro de posicionamento.
	Vector vecConeSpread = VECTOR_CONE_10DEGREES;
	const float RTN_ACCURACY_FALLOFF_START = 1000.0f;
	const float RTN_ACCURACY_FALLOFF_END = 2048.0f;
	float flDistToEnemy = ( m_hEnemy->GetAbsOrigin() - vecShootOrigin ).Length();
	if( flDistToEnemy > RTN_ACCURACY_FALLOFF_START )
	{
		float t = ( flDistToEnemy - RTN_ACCURACY_FALLOFF_START ) / ( RTN_ACCURACY_FALLOFF_END - RTN_ACCURACY_FALLOFF_START );
		if( t > 1.0f ) t = 1.0f;
		vecConeSpread = vecConeSpread * ( 1.0f + t );	// ate 2x o cone no limite do alcance
	}

	// RTN: com weapon_script, o dano vem do MonsterDamage da municao da arma,
	// escalado pela dificuldade com a MESMA razao do skill.cfg do HL
	// (sk_9mmAR_bullet do nivel atual / do nivel 1 = 1.0 / 1.33 / 1.67).
	// Sem weapon_script (iDamage 0): dano do skill.cfg, como sempre foi.
	int iScriptDamage = 0;
	if ( m_iScriptDamage > 0 )
	{
		float flBase = CVAR_GET_FLOAT( "sk_9mmAR_bullet1" );
		float flScale = ( flBase > 0.0f ) ? ( gSkillData.monDmgMP5 / flBase ) : 1.0f;
		iScriptDamage = (int)( m_iScriptDamage * flScale + 0.5f );
		if ( iScriptDamage < 1 )
			iScriptDamage = 1;
	}

	g_pszRTNShotAmmo = FStringNull( m_iszScriptAmmo ) ? NULL : STRING( m_iszScriptAmmo );	// RTN: Penetration da municao
	FireBullets(1, vecShootOrigin, vecShootDir, vecConeSpread, 2048, BULLET_MONSTER_MP5, 4, iScriptDamage ); // shoot +-5 degrees (perto; alarga a distancia, ver RTN_ACCURACY_FALLOFF_*)
	g_pszRTNShotAmmo = NULL;

	pev->effects |= EF_MUZZLEFLASH;
	
	m_cAmmoLoaded--;// take away a bullet!

	Vector angDir = UTIL_VecToAngles( vecShootDir );
	SetBlending( 0, -angDir.x );
}

//=========================================================
// Shoot
//=========================================================
void CHGrunt :: Shotgun ( void )
{
	if (m_hEnemy == NULL)
	{
		return;
	}

	Vector vecShootOrigin = GetGunPosition();
	Vector vecShootDir = ShootAtEnemy( vecShootOrigin );

	UTIL_MakeVectors ( GetAbsAngles() );

	Vector	vecShellVelocity = gpGlobals->v_right * RANDOM_FLOAT(40,90) + gpGlobals->v_up * RANDOM_FLOAT(75,200) + gpGlobals->v_forward * RANDOM_FLOAT(-40, 40);
	EjectBrass ( vecShootOrigin - vecShootDir * 24, vecShellVelocity, GetAbsAngles().y, m_iShotgunShell, TE_BOUNCE_SHOTSHELL); 
	FireBullets(gSkillData.hgruntShotgunPellets, vecShootOrigin, vecShootDir, VECTOR_CONE_15DEGREES, 2048, BULLET_PLAYER_BUCKSHOT, 0 ); // shoot +-7.5 degrees

	pev->effects |= EF_MUZZLEFLASH;
	
	m_cAmmoLoaded--;// take away a bullet!

	Vector angDir = UTIL_VecToAngles( vecShootDir );
	SetBlending( 0, -angDir.x );
}

//=========================================================
// HandleAnimEvent - catches the monster-specific messages
// that occur when tagged animation frames are played.
//=========================================================
void CHGrunt :: HandleAnimEvent( MonsterEvent_t *pEvent )
{
	Vector	vecShootDir;
	Vector	vecShootOrigin;

	switch( pEvent->event )
	{
		case HGRUNT_AE_DROP_GUN:
			// RTN: nao dropa mais arma classica do HL aqui - a decisao de
			// soltar algo (e de trocar o bodygroup pra GUN_NONE) ja aconteceu
			// antes, em Killed()/DropRandomLoot(), no momento da morte (nao
			// no meio da animacao). Mantido como no-op explicito pra nao cair
			// no default do switch (CSquadMonster::HandleAnimEvent).
			break;

		case HGRUNT_AE_RELOAD:
			EMIT_SOUND( ENT(pev), CHAN_WEAPON, "hgrunt/gr_reload1.wav", 1, ATTN_NORM );
			m_cAmmoLoaded = m_cClipSize;
			ClearConditions(bits_COND_NO_AMMO_LOADED);
			break;

		case HGRUNT_AE_GREN_TOSS:
		{
			UTIL_MakeVectors( GetAbsAngles() );
			// CGrenade::ShootTimed( pev, GetAbsOrigin() + gpGlobals->v_forward * 34 + Vector (0, 0, 32), m_vecTossVelocity, 3.5 );
			CGrenade::ShootTimed( pev, GetGunPosition(), m_vecTossVelocity, 3.5 );

			m_fThrowGrenade = FALSE;
			m_flNextGrenadeCheck = gpGlobals->time + 6;// wait six seconds before even looking again to see if a grenade can be thrown.
			// !!!LATER - when in a group, only try to throw grenade if ordered.
		}
		break;

		case HGRUNT_AE_GREN_LAUNCH:
		{
			EMIT_SOUND(ENT(pev), CHAN_WEAPON, "weapons/glauncher.wav", 0.8, ATTN_NORM);
			CGrenade::ShootContact( pev, GetGunPosition(), m_vecTossVelocity );
			m_fThrowGrenade = FALSE;
			if (g_iSkillLevel == SKILL_HARD)
				m_flNextGrenadeCheck = gpGlobals->time + RANDOM_FLOAT( 2, 5 );// wait a random amount of time before shooting again
			else
				m_flNextGrenadeCheck = gpGlobals->time + 6;// wait six seconds before even looking again to see if a grenade can be thrown.
		}
		break;

		case HGRUNT_AE_GREN_DROP:
		{
			UTIL_MakeVectors( GetAbsAngles() );
			CGrenade::ShootTimed( pev, GetAbsOrigin() + gpGlobals->v_forward * 17 - gpGlobals->v_right * 27 + gpGlobals->v_up * 6, g_vecZero, 3 );
		}
		break;

		case HGRUNT_AE_BURST1:
		{
			if ( HasWeapon( HGRUNT_9MMAR ))
			{
				Shoot();

				// the first round of the three round burst plays the sound and puts a sound in the world sound list.
				if ( RANDOM_LONG(0,1) )
				{
					EMIT_SOUND( ENT(pev), CHAN_WEAPON, "hgrunt/gr_mgun1.wav", 1, ATTN_NORM );
				}
				else
				{
					EMIT_SOUND( ENT(pev), CHAN_WEAPON, "hgrunt/gr_mgun2.wav", 1, ATTN_NORM );
				}
			}
			else
			{
				Shotgun( );

				EMIT_SOUND(ENT(pev), CHAN_WEAPON, "weapons/sbarrel1.wav", 1, ATTN_NORM );
			}
		
			CSoundEnt::InsertSound ( bits_SOUND_COMBAT, GetAbsOrigin(), 384, 0.3 );
		}
		break;

		case HGRUNT_AE_BURST2:
		case HGRUNT_AE_BURST3:
			Shoot();
			break;

		case HGRUNT_AE_KICK:
		{
			CBaseEntity *pHurt = Kick();

			if ( pHurt )
			{
				// SOUND HERE!
				UTIL_MakeVectors( GetAbsAngles() );
				pHurt->pev->punchangle.x = 15;
				pHurt->SetAbsVelocity( pHurt->GetAbsVelocity() + gpGlobals->v_forward * 100 + gpGlobals->v_up * 50 );
				pHurt->TakeDamage( pev, pev, gSkillData.hgruntDmgKick, DMG_CLUB );
			}
		}
		break;

		case HGRUNT_AE_CAUGHT_ENEMY:
		{
			if ( FOkToSpeak() )
			{
				SENTENCEG_PlayRndSz(ENT(pev), "HG_ALERT", HGRUNT_SENTENCE_VOLUME, GRUNT_ATTN, 0, m_voicePitch);
				 JustSpoke();
			}

		}

		default:
			CSquadMonster::HandleAnimEvent( pEvent );
			break;
	}
}

//=========================================================
// Spawn
//=========================================================
void CHGrunt :: Spawn()
{
	Precache( );

	if (pev->model)
		SET_MODEL(ENT(pev), STRING(pev->model)); //LRC
	else
		SET_MODEL(ENT(pev), "models/hgrunt.mdl");

	UTIL_SetSize(pev, VEC_HUMAN_HULL_MIN, VEC_HUMAN_HULL_MAX);

	pev->solid			= SOLID_SLIDEBOX;
	pev->movetype		= MOVETYPE_STEP;
	m_bloodColor		= BLOOD_COLOR_RED;
	pev->effects		= 0;

	// RTN: centro da coleira territorial - capturado uma unica vez aqui,
	// antes de qualquer AI mover o grunt. Ver HGRUNT_LEASH_RADIUS (hgrunt.h).
	if ( m_vecPostOrigin == g_vecZero )
		m_vecPostOrigin = GetAbsOrigin();

	if (!pev->health) 
		pev->health	= gSkillData.hgruntHealth;

	m_flFieldOfView		= 0.2;// indicates the width of this monster's forward view cone ( as a dotproduct result )
	m_MonsterState		= MONSTERSTATE_NONE;
	m_flNextGrenadeCheck = gpGlobals->time + 1;
	m_flNextPainTime	= gpGlobals->time;
	m_iSentence			= HGRUNT_SENT_NONE;

	m_afCapability		= bits_CAP_SQUAD | bits_CAP_TURN_HEAD | bits_CAP_DOORS_GROUP;

	m_fEnemyEluded		= FALSE;
	m_fFirstEncounter	= TRUE;// this is true when the grunt spawns, because he hasn't encountered an enemy yet.

	m_HackedGunPos = Vector ( 0, 0, 55 );

	// RTN: resolve arma de script -> municao -> MonsterDamage (no-op sem weapon_script)
	SetScriptWeapon( m_iszWeaponScript );

	if (!m_bHaveWeapons)
	{
		// initialize to original values
		AddWeapon( HGRUNT_9MMAR );
		AddWeapon( HGRUNT_HANDGRENADE );
		// AddWeapon( HGRUNT_SHOTGUN );
		// AddWeapon( HGRUNT_9MMAR );
		// AddWeapon( HGRUNT_GRENADELAUNCHER );
	}

	if (HasWeapon( HGRUNT_SHOTGUN ))
	{
		SetBodygroup( GUN_GROUP, GUN_SHOTGUN );
		m_cClipSize		= 8;
	}
	else
	{
		m_cClipSize		= GRUNT_CLIP_SIZE;
	}
	m_cAmmoLoaded		= m_cClipSize;

	if ( HasWeapon( HGRUNT_SHOTGUN ))
	{
		SetBodygroup( HEAD_GROUP, HEAD_SHOTGUN);
	}
	else if ( HasWeapon( HGRUNT_GRENADELAUNCHER ))
	{
		SetBodygroup( HEAD_GROUP, HEAD_M203 );
	}

	CTalkMonster::g_talkWaitTime = 0;

	MonsterInit();
	InitFlashlight();
}

//=========================================================
// Precache - precaches all resources this monster needs
//=========================================================
void CHGrunt :: Precache()
{
	if (pev->model)
		PRECACHE_MODEL((char*)STRING(pev->model)); //LRC
	else
		PRECACHE_MODEL("models/hgrunt.mdl");

	PRECACHE_SOUND( "hgrunt/gr_mgun1.wav" );
	PRECACHE_SOUND( "hgrunt/gr_mgun2.wav" );
	
	PRECACHE_SOUND( "hgrunt/gr_die1.wav" );
	PRECACHE_SOUND( "hgrunt/gr_die2.wav" );
	PRECACHE_SOUND( "hgrunt/gr_die3.wav" );

	PRECACHE_SOUND( "hgrunt/gr_pain1.wav" );
	PRECACHE_SOUND( "hgrunt/gr_pain2.wav" );
	PRECACHE_SOUND( "hgrunt/gr_pain3.wav" );
	PRECACHE_SOUND( "hgrunt/gr_pain4.wav" );
	PRECACHE_SOUND( "hgrunt/gr_pain5.wav" );

	PRECACHE_SOUND( "hgrunt/gr_reload1.wav" );

	PRECACHE_SOUND( "weapons/glauncher.wav" );

	PRECACHE_SOUND( "weapons/sbarrel1.wav" );

	PRECACHE_SOUND("zombie/claw_miss2.wav");// because we use the basemonster SWIPE animation event

	// get voice pitch
	if (RANDOM_LONG(0,1))
		m_voicePitch = 109 + RANDOM_LONG(0,7);
	else
		m_voicePitch = 100;

	m_iBrassShell = PRECACHE_MODEL ("models/shell.mdl");// brass shell
	m_iShotgunShell = PRECACHE_MODEL ("models/shotgunshell.mdl");
}	

//=========================================================
// start task
//=========================================================
void CHGrunt :: StartTask ( Task_t *pTask )
{
	m_iTaskStatus = TASKSTATUS_RUNNING;

	switch ( pTask->iTask )
	{
	case TASK_GRUNT_CHECK_FIRE:
		if ( !NoFriendlyFire() )
		{
			SetConditions( bits_COND_GRUNT_NOFIRE );
		}
		TaskComplete();
		break;

	case TASK_GRUNT_SPEAK_SENTENCE:
		SpeakSentence();
		TaskComplete();
		break;
	
	case TASK_WALK_PATH:
	case TASK_RUN_PATH:
		// grunt no longer assumes he is covered if he moves
		Forget( bits_MEMORY_INCOVER );
		CSquadMonster ::StartTask( pTask );
		break;

	case TASK_RELOAD:
		m_IdealActivity = ACT_RELOAD;
		break;

	case TASK_GRUNT_FACE_TOSS_DIR:
		break;

	case TASK_FACE_IDEAL:
	case TASK_FACE_ENEMY:
		CSquadMonster :: StartTask( pTask );
		if (pev->movetype == MOVETYPE_FLY)
		{
			m_IdealActivity = ACT_GLIDE;
		}
		break;

	default: 
		CSquadMonster :: StartTask( pTask );
		break;
	}
}

//=========================================================
// RunTask
//=========================================================
void CHGrunt :: RunTask ( Task_t *pTask )
{
	switch ( pTask->iTask )
	{
	case TASK_GRUNT_FACE_TOSS_DIR:
		{
			// project a point along the toss vector and turn to face that point.
			MakeIdealYaw( GetAbsOrigin() + m_vecTossVelocity * 64 );
			ChangeYaw( pev->yaw_speed );

			if ( FacingIdeal() )
			{
				m_iTaskStatus = TASKSTATUS_COMPLETE;
			}
			break;
		}
	default:
		{
			CSquadMonster :: RunTask( pTask );
			break;
		}
	}
}

//=========================================================
// PainSound
//=========================================================
void CHGrunt :: PainSound ( void )
{
	if ( gpGlobals->time > m_flNextPainTime )
	{
#if 0
		if ( RANDOM_LONG(0,99) < 5 )
		{
			// pain sentences are rare
			if (FOkToSpeak())
			{
				SENTENCEG_PlayRndSz(ENT(pev), "HG_PAIN", HGRUNT_SENTENCE_VOLUME, ATTN_NORM, 0, PITCH_NORM);
				JustSpoke();
				return;
			}
		}
#endif 
		switch ( RANDOM_LONG(0,6) )
		{
		case 0:	
			EMIT_SOUND( ENT(pev), CHAN_VOICE, "hgrunt/gr_pain3.wav", 1, ATTN_NORM );	
			break;
		case 1:
			EMIT_SOUND( ENT(pev), CHAN_VOICE, "hgrunt/gr_pain4.wav", 1, ATTN_NORM );	
			break;
		case 2:
			EMIT_SOUND( ENT(pev), CHAN_VOICE, "hgrunt/gr_pain5.wav", 1, ATTN_NORM );	
			break;
		case 3:
			EMIT_SOUND( ENT(pev), CHAN_VOICE, "hgrunt/gr_pain1.wav", 1, ATTN_NORM );	
			break;
		case 4:
			EMIT_SOUND( ENT(pev), CHAN_VOICE, "hgrunt/gr_pain2.wav", 1, ATTN_NORM );	
			break;
		}

		m_flNextPainTime = gpGlobals->time + 1;
	}
}

//=========================================================
// DeathSound 
//=========================================================
void CHGrunt :: DeathSound ( void )
{
	switch ( RANDOM_LONG(0,2) )
	{
	case 0:	
		EMIT_SOUND( ENT(pev), CHAN_VOICE, "hgrunt/gr_die1.wav", 1, ATTN_IDLE );	
		break;
	case 1:
		EMIT_SOUND( ENT(pev), CHAN_VOICE, "hgrunt/gr_die2.wav", 1, ATTN_IDLE );	
		break;
	case 2:
		EMIT_SOUND( ENT(pev), CHAN_VOICE, "hgrunt/gr_die3.wav", 1, ATTN_IDLE );	
		break;
	}
}

//=========================================================
// AI Schedules Specific to this monster
//=========================================================

//=========================================================
// GruntFail
//=========================================================
Task_t	tlGruntFail[] =
{
	{ TASK_STOP_MOVING,			0				},
	{ TASK_SET_ACTIVITY,		(float)ACT_IDLE },
	{ TASK_WAIT,				(float)2		},
	{ TASK_WAIT_PVS,			(float)0		},
};

Schedule_t	slGruntFail[] =
{
	{
		tlGruntFail,
		ARRAYSIZE ( tlGruntFail ),
		bits_COND_CAN_RANGE_ATTACK1 |
		bits_COND_CAN_RANGE_ATTACK2 |
		bits_COND_CAN_MELEE_ATTACK1 |
		bits_COND_CAN_MELEE_ATTACK2,
		0,
		"Grunt Fail"
	},
};

//=========================================================
// Grunt Combat Fail
//=========================================================
Task_t	tlGruntCombatFail[] =
{
	{ TASK_STOP_MOVING,			0				},
	{ TASK_SET_ACTIVITY,		(float)ACT_IDLE },
	{ TASK_WAIT_FACE_ENEMY,		(float)2		},
	{ TASK_WAIT_PVS,			(float)0		},
};

Schedule_t	slGruntCombatFail[] =
{
	{
		tlGruntCombatFail,
		ARRAYSIZE ( tlGruntCombatFail ),
		bits_COND_CAN_RANGE_ATTACK1	|
		bits_COND_CAN_RANGE_ATTACK2,
		0,
		"Grunt Combat Fail"
	},
};

//=========================================================
// Victory dance!
//=========================================================
Task_t	tlGruntVictoryDance[] =
{
	{ TASK_STOP_MOVING,						(float)0					},
	{ TASK_FACE_ENEMY,						(float)0					},
	{ TASK_WAIT,							(float)1.5					},
	{ TASK_GET_PATH_TO_ENEMY_CORPSE,		(float)0					},
	{ TASK_WALK_PATH,						(float)0					},
	{ TASK_WAIT_FOR_MOVEMENT,				(float)0					},
	{ TASK_FACE_ENEMY,						(float)0					},
	{ TASK_PLAY_SEQUENCE,					(float)ACT_VICTORY_DANCE	},
};

Schedule_t	slGruntVictoryDance[] =
{
	{ 
		tlGruntVictoryDance,
		ARRAYSIZE ( tlGruntVictoryDance ), 
		bits_COND_NEW_ENEMY		|
		bits_COND_LIGHT_DAMAGE	|
		bits_COND_HEAVY_DAMAGE,
		0,
		"GruntVictoryDance"
	},
};

//=========================================================
// Establish line of fire - move to a position that allows
// the grunt to attack.
//
// Primeiro tenta achar o node mais perto de si mesmo que já resolve
// (TASK_FIND_LINE_OF_FIRE_FROM_ENEMY) — evita atravessar campo aberto
// quando existe uma posição de tiro bem mais próxima. Só se isso falhar
// (sem node graph nesse mapa, ou nenhum node serve) cai pro
// SCHED_GRUNT_ELOF_BLIND, que é o comportamento antigo (anda reto na
// direção do inimigo até ter mira, sem noção nenhuma de exposição).
//=========================================================
Task_t tlGruntEstablishLineOfFire[] =
{
	{ TASK_SET_FAIL_SCHEDULE,				(float)SCHED_GRUNT_ELOF_BLIND	},
	{ TASK_FIND_LINE_OF_FIRE_FROM_ENEMY,	(float)0						},
	{ TASK_GRUNT_SPEAK_SENTENCE,			(float)0						},
	{ TASK_RUN_PATH,						(float)0						},
	{ TASK_WAIT_FOR_MOVEMENT,				(float)0						},
};

Schedule_t slGruntEstablishLineOfFire[] =
{
	{
		tlGruntEstablishLineOfFire,
		ARRAYSIZE ( tlGruntEstablishLineOfFire ),
		bits_COND_NEW_ENEMY			|
		bits_COND_ENEMY_DEAD		|
		bits_COND_CAN_RANGE_ATTACK1	|
		bits_COND_CAN_MELEE_ATTACK1	|
		bits_COND_CAN_RANGE_ATTACK2	|
		bits_COND_CAN_MELEE_ATTACK2	|
		bits_COND_HEAR_SOUND,

		bits_SOUND_DANGER,
		"GruntEstablishLineOfFire"
	},
};

//=========================================================
// versão antiga do establish line of fire: anda reto pro inimigo até
// enxergar, sem noção de cobertura. Só entra como fallback quando o
// FindLineOfFire (acima) não acha nenhum node que sirva.
//=========================================================
Task_t tlGruntEstablishLineOfFireBlind[] =
{
	{ TASK_SET_FAIL_SCHEDULE,	(float)SCHED_GRUNT_ELOF_FAIL	},
	{ TASK_GET_PATH_TO_ENEMY,	(float)0						},
	{ TASK_GRUNT_SPEAK_SENTENCE,(float)0						},
	{ TASK_RUN_PATH,			(float)0						},
	{ TASK_WAIT_FOR_MOVEMENT,	(float)0						},
};

Schedule_t slGruntEstablishLineOfFireBlind[] =
{
	{
		tlGruntEstablishLineOfFireBlind,
		ARRAYSIZE ( tlGruntEstablishLineOfFireBlind ),
		bits_COND_NEW_ENEMY			|
		bits_COND_ENEMY_DEAD		|
		bits_COND_CAN_RANGE_ATTACK1	|
		bits_COND_CAN_MELEE_ATTACK1	|
		bits_COND_CAN_RANGE_ATTACK2	|
		bits_COND_CAN_MELEE_ATTACK2	|
		bits_COND_HEAR_SOUND,

		bits_SOUND_DANGER,
		"GruntEstablishLineOfFireBlind"
	},
};

//=========================================================
// GruntFoundEnemy - grunt established sight with an enemy
// that was hiding from the squad.
//=========================================================
Task_t	tlGruntFoundEnemy[] =
{
	{ TASK_STOP_MOVING,				0							},
	{ TASK_FACE_ENEMY,				(float)0					},
	{ TASK_PLAY_SEQUENCE_FACE_ENEMY,(float)ACT_SIGNAL1			},
};

Schedule_t	slGruntFoundEnemy[] =
{
	{ 
		tlGruntFoundEnemy,
		ARRAYSIZE ( tlGruntFoundEnemy ), 
		bits_COND_HEAR_SOUND,
		
		bits_SOUND_DANGER,
		"GruntFoundEnemy"
	},
};

//=========================================================
// GruntCombatFace Schedule
//=========================================================
Task_t	tlGruntCombatFace1[] =
{
	{ TASK_STOP_MOVING,				0							},
	{ TASK_SET_ACTIVITY,			(float)ACT_IDLE				},
	{ TASK_FACE_ENEMY,				(float)0					},
	{ TASK_WAIT,					(float)1.5					},
	{ TASK_SET_SCHEDULE,			(float)SCHED_GRUNT_SWEEP	},
};

Schedule_t	slGruntCombatFace[] =
{
	{ 
		tlGruntCombatFace1,
		ARRAYSIZE ( tlGruntCombatFace1 ), 
		bits_COND_NEW_ENEMY				|
		bits_COND_ENEMY_DEAD			|
		bits_COND_CAN_RANGE_ATTACK1		|
		bits_COND_CAN_RANGE_ATTACK2,
		0,
		"Combat Face"
	},
};

//=========================================================
// Suppressing fire - don't stop shooting until the clip is
// empty or grunt gets hurt.
//=========================================================
Task_t	tlGruntSignalSuppress[] =
{
	{ TASK_STOP_MOVING,					0						},
	{ TASK_FACE_IDEAL,					(float)0				},
	{ TASK_PLAY_SEQUENCE_FACE_ENEMY,	(float)ACT_SIGNAL2		},
	{ TASK_FACE_ENEMY,					(float)0				},
	{ TASK_GRUNT_CHECK_FIRE,			(float)0				},
	{ TASK_RANGE_ATTACK1,				(float)0				},
	{ TASK_FACE_ENEMY,					(float)0				},
	{ TASK_GRUNT_CHECK_FIRE,			(float)0				},
	{ TASK_RANGE_ATTACK1,				(float)0				},
	{ TASK_FACE_ENEMY,					(float)0				},
	{ TASK_GRUNT_CHECK_FIRE,			(float)0				},
	{ TASK_RANGE_ATTACK1,				(float)0				},
	{ TASK_FACE_ENEMY,					(float)0				},
	{ TASK_GRUNT_CHECK_FIRE,			(float)0				},
	{ TASK_RANGE_ATTACK1,				(float)0				},
	{ TASK_FACE_ENEMY,					(float)0				},
	{ TASK_GRUNT_CHECK_FIRE,			(float)0				},
	{ TASK_RANGE_ATTACK1,				(float)0				},
};

Schedule_t	slGruntSignalSuppress[] =
{
	{ 
		tlGruntSignalSuppress,
		ARRAYSIZE ( tlGruntSignalSuppress ), 
		bits_COND_ENEMY_DEAD		|
		bits_COND_LIGHT_DAMAGE		|
		bits_COND_HEAVY_DAMAGE		|
		bits_COND_HEAR_SOUND		|
		bits_COND_GRUNT_NOFIRE		|
		bits_COND_NO_AMMO_LOADED,

		bits_SOUND_DANGER,
		"SignalSuppress"
	},
};

Task_t	tlGruntSuppress[] =
{
	{ TASK_STOP_MOVING,			0							},
	{ TASK_FACE_ENEMY,			(float)0					},
	{ TASK_GRUNT_CHECK_FIRE,	(float)0					},
	{ TASK_RANGE_ATTACK1,		(float)0					},
	{ TASK_FACE_ENEMY,			(float)0					},
	{ TASK_GRUNT_CHECK_FIRE,	(float)0					},
	{ TASK_RANGE_ATTACK1,		(float)0					},
	{ TASK_FACE_ENEMY,			(float)0					},
	{ TASK_GRUNT_CHECK_FIRE,	(float)0					},
	{ TASK_RANGE_ATTACK1,		(float)0					},
	{ TASK_FACE_ENEMY,			(float)0					},
	{ TASK_GRUNT_CHECK_FIRE,	(float)0					},
	{ TASK_RANGE_ATTACK1,		(float)0					},
	{ TASK_FACE_ENEMY,			(float)0					},
	{ TASK_GRUNT_CHECK_FIRE,	(float)0					},
	{ TASK_RANGE_ATTACK1,		(float)0					},
};

Schedule_t	slGruntSuppress[] =
{
	{ 
		tlGruntSuppress,
		ARRAYSIZE ( tlGruntSuppress ), 
		bits_COND_ENEMY_DEAD		|
		bits_COND_LIGHT_DAMAGE		|
		bits_COND_HEAVY_DAMAGE		|
		bits_COND_HEAR_SOUND		|
		bits_COND_GRUNT_NOFIRE		|
		bits_COND_NO_AMMO_LOADED,

		bits_SOUND_DANGER,
		"Suppress"
	},
};


//=========================================================
// grunt wait in cover - we don't allow danger or the ability
// to attack to break a grunt's run to cover schedule, but
// when a grunt is in cover, we do want them to attack if they can.
//=========================================================
Task_t	tlGruntWaitInCover[] =
{
	{ TASK_STOP_MOVING,				(float)0					},
	{ TASK_SET_ACTIVITY,			(float)ACT_IDLE				},
	{ TASK_WAIT_FACE_ENEMY,			(float)1					},
};

Schedule_t	slGruntWaitInCover[] =
{
	{ 
		tlGruntWaitInCover,
		ARRAYSIZE ( tlGruntWaitInCover ), 
		bits_COND_NEW_ENEMY			|
		bits_COND_HEAR_SOUND		|
		bits_COND_CAN_RANGE_ATTACK1	|
		bits_COND_CAN_RANGE_ATTACK2	|
		bits_COND_CAN_MELEE_ATTACK1	|
		bits_COND_CAN_MELEE_ATTACK2,

		bits_SOUND_DANGER,
		"GruntWaitInCover"
	},
};

//=========================================================
// run to cover.
// !!!BUGBUG - set a decent fail schedule here.
//=========================================================
Task_t	tlGruntTakeCover1[] =
{
	{ TASK_STOP_MOVING,				(float)0							},
	{ TASK_SET_FAIL_SCHEDULE,		(float)SCHED_GRUNT_TAKECOVER_FAILED	},
	{ TASK_WAIT,					(float)0.2							},
	{ TASK_FIND_COVER_FROM_ENEMY,	(float)0							},
	{ TASK_GRUNT_SPEAK_SENTENCE,	(float)0							},
	{ TASK_RUN_PATH,				(float)0							},
	{ TASK_WAIT_FOR_MOVEMENT,		(float)0							},
	{ TASK_REMEMBER,				(float)bits_MEMORY_INCOVER			},
	{ TASK_SET_SCHEDULE,			(float)SCHED_GRUNT_WAIT_FACE_ENEMY	},
};

Schedule_t	slGruntTakeCover[] =
{
	{ 
		tlGruntTakeCover1,
		ARRAYSIZE ( tlGruntTakeCover1 ), 
		0,
		0,
		"TakeCover"
	},
};

//=========================================================
// drop grenade then run to cover.
//=========================================================
Task_t	tlGruntGrenadeCover1[] =
{
	{ TASK_STOP_MOVING,						(float)0							},
	{ TASK_FIND_COVER_FROM_ENEMY,			(float)99							},
	{ TASK_FIND_FAR_NODE_COVER_FROM_ENEMY,	(float)384							},
	{ TASK_PLAY_SEQUENCE,					(float)ACT_SPECIAL_ATTACK1			},
	{ TASK_CLEAR_MOVE_WAIT,					(float)0							},
	{ TASK_RUN_PATH,						(float)0							},
	{ TASK_WAIT_FOR_MOVEMENT,				(float)0							},
	{ TASK_SET_SCHEDULE,					(float)SCHED_GRUNT_WAIT_FACE_ENEMY	},
};

Schedule_t	slGruntGrenadeCover[] =
{
	{ 
		tlGruntGrenadeCover1,
		ARRAYSIZE ( tlGruntGrenadeCover1 ), 
		0,
		0,
		"GrenadeCover"
	},
};


//=========================================================
// drop grenade then run to cover.
//=========================================================
Task_t	tlGruntTossGrenadeCover1[] =
{
	{ TASK_FACE_ENEMY,						(float)0							},
	{ TASK_RANGE_ATTACK2, 					(float)0							},
	{ TASK_SET_SCHEDULE,					(float)SCHED_TAKE_COVER_FROM_ENEMY	},
};

Schedule_t	slGruntTossGrenadeCover[] =
{
	{ 
		tlGruntTossGrenadeCover1,
		ARRAYSIZE ( tlGruntTossGrenadeCover1 ), 
		0,
		0,
		"TossGrenadeCover"
	},
};

//=========================================================
// hide from the loudest sound source (to run from grenade)
//=========================================================
Task_t	tlGruntTakeCoverFromBestSound[] =
{
	{ TASK_SET_FAIL_SCHEDULE,			(float)SCHED_COWER			},// duck and cover if cannot move from explosion
	{ TASK_STOP_MOVING,					(float)0					},
	{ TASK_FIND_COVER_FROM_BEST_SOUND,	(float)0					},
	{ TASK_RUN_PATH,					(float)0					},
	{ TASK_WAIT_FOR_MOVEMENT,			(float)0					},
	{ TASK_REMEMBER,					(float)bits_MEMORY_INCOVER	},
	{ TASK_TURN_LEFT,					(float)179					},
};

Schedule_t	slGruntTakeCoverFromBestSound[] =
{
	{ 
		tlGruntTakeCoverFromBestSound,
		ARRAYSIZE ( tlGruntTakeCoverFromBestSound ), 
		0,
		0,
		"GruntTakeCoverFromBestSound"
	},
};

//=========================================================
// Grunt reload schedule
//=========================================================
Task_t	tlGruntHideReload[] =
{
	{ TASK_STOP_MOVING,				(float)0					},
	{ TASK_SET_FAIL_SCHEDULE,		(float)SCHED_RELOAD			},
	{ TASK_FIND_COVER_FROM_ENEMY,	(float)0					},
	{ TASK_RUN_PATH,				(float)0					},
	{ TASK_WAIT_FOR_MOVEMENT,		(float)0					},
	{ TASK_REMEMBER,				(float)bits_MEMORY_INCOVER	},
	{ TASK_FACE_ENEMY,				(float)0					},
	{ TASK_PLAY_SEQUENCE,			(float)ACT_RELOAD			},
};

Schedule_t slGruntHideReload[] = 
{
	{
		tlGruntHideReload,
		ARRAYSIZE ( tlGruntHideReload ),
		bits_COND_HEAVY_DAMAGE	|
		bits_COND_HEAR_SOUND,

		bits_SOUND_DANGER,
		"GruntHideReload"
	}
};

//=========================================================
// Do a turning sweep of the area
//=========================================================
Task_t	tlGruntSweep[] =
{
	{ TASK_TURN_LEFT,			(float)179	},
	{ TASK_WAIT,				(float)1	},
	{ TASK_TURN_LEFT,			(float)179	},
	{ TASK_WAIT,				(float)1	},
};

Schedule_t	slGruntSweep[] =
{
	{ 
		tlGruntSweep,
		ARRAYSIZE ( tlGruntSweep ), 
		
		bits_COND_NEW_ENEMY		|
		bits_COND_LIGHT_DAMAGE	|
		bits_COND_HEAVY_DAMAGE	|
		bits_COND_CAN_RANGE_ATTACK1	|
		bits_COND_CAN_RANGE_ATTACK2	|
		bits_COND_HEAR_SOUND,

		bits_SOUND_WORLD		|// sound flags
		bits_SOUND_DANGER		|
		bits_SOUND_PLAYER,

		"Grunt Sweep"
	},
};

//=========================================================
// primary range attack. Overriden because base class stops attacking when the enemy is occluded.
// grunt's grenade toss requires the enemy be occluded.
//=========================================================
Task_t	tlGruntRangeAttack1A[] =
{
	{ TASK_STOP_MOVING,			(float)0		},
	{ TASK_PLAY_SEQUENCE_FACE_ENEMY,		(float)ACT_CROUCH },
	{ TASK_GRUNT_CHECK_FIRE,	(float)0		},
	{ TASK_RANGE_ATTACK1,		(float)0		},
	{ TASK_FACE_ENEMY,			(float)0		},
	{ TASK_GRUNT_CHECK_FIRE,	(float)0		},
	{ TASK_RANGE_ATTACK1,		(float)0		},
	{ TASK_FACE_ENEMY,			(float)0		},
	{ TASK_GRUNT_CHECK_FIRE,	(float)0		},
	{ TASK_RANGE_ATTACK1,		(float)0		},
	{ TASK_FACE_ENEMY,			(float)0		},
	{ TASK_GRUNT_CHECK_FIRE,	(float)0		},
	{ TASK_RANGE_ATTACK1,		(float)0		},
};

Schedule_t	slGruntRangeAttack1A[] =
{
	{ 
		tlGruntRangeAttack1A,
		ARRAYSIZE ( tlGruntRangeAttack1A ), 
		bits_COND_NEW_ENEMY			|
		bits_COND_ENEMY_DEAD		|
		bits_COND_HEAVY_DAMAGE		|
		bits_COND_ENEMY_OCCLUDED	|
		bits_COND_HEAR_SOUND		|
		bits_COND_GRUNT_NOFIRE		|
		bits_COND_NO_AMMO_LOADED,
		
		bits_SOUND_DANGER,
		"Range Attack1A"
	},
};


//=========================================================
// primary range attack. Overriden because base class stops attacking when the enemy is occluded.
// grunt's grenade toss requires the enemy be occluded.
//=========================================================
Task_t	tlGruntRangeAttack1B[] =
{
	{ TASK_STOP_MOVING,				(float)0		},
	{ TASK_PLAY_SEQUENCE_FACE_ENEMY,(float)ACT_IDLE_ANGRY  },
	{ TASK_GRUNT_CHECK_FIRE,	(float)0		},
	{ TASK_RANGE_ATTACK1,		(float)0		},
	{ TASK_FACE_ENEMY,			(float)0		},
	{ TASK_GRUNT_CHECK_FIRE,	(float)0		},
	{ TASK_RANGE_ATTACK1,		(float)0		},
	{ TASK_FACE_ENEMY,			(float)0		},
	{ TASK_GRUNT_CHECK_FIRE,	(float)0		},
	{ TASK_RANGE_ATTACK1,		(float)0		},
	{ TASK_FACE_ENEMY,			(float)0		},
	{ TASK_GRUNT_CHECK_FIRE,	(float)0		},
	{ TASK_RANGE_ATTACK1,		(float)0		},
};

Schedule_t	slGruntRangeAttack1B[] =
{
	{ 
		tlGruntRangeAttack1B,
		ARRAYSIZE ( tlGruntRangeAttack1B ), 
		bits_COND_NEW_ENEMY			|
		bits_COND_ENEMY_DEAD		|
		bits_COND_HEAVY_DAMAGE		|
		bits_COND_ENEMY_OCCLUDED	|
		bits_COND_NO_AMMO_LOADED	|
		bits_COND_GRUNT_NOFIRE		|
		bits_COND_HEAR_SOUND,
		
		bits_SOUND_DANGER,
		"Range Attack1B"
	},
};

//=========================================================
// secondary range attack. Overriden because base class stops attacking when the enemy is occluded.
// grunt's grenade toss requires the enemy be occluded.
//=========================================================
Task_t	tlGruntRangeAttack2[] =
{
	{ TASK_STOP_MOVING,				(float)0					},
	{ TASK_GRUNT_FACE_TOSS_DIR,		(float)0					},
	{ TASK_PLAY_SEQUENCE,			(float)ACT_RANGE_ATTACK2	},
	{ TASK_SET_SCHEDULE,			(float)SCHED_GRUNT_WAIT_FACE_ENEMY	},// don't run immediately after throwing grenade.
};

Schedule_t	slGruntRangeAttack2[] =
{
	{ 
		tlGruntRangeAttack2,
		ARRAYSIZE ( tlGruntRangeAttack2 ), 
		0,
		0,
		"RangeAttack2"
	},
};


//=========================================================
// repel 
//=========================================================
Task_t	tlGruntRepel[] =
{
	{ TASK_STOP_MOVING,			(float)0		},
	{ TASK_FACE_IDEAL,			(float)0		},
	{ TASK_PLAY_SEQUENCE,		(float)ACT_GLIDE 	},
};

Schedule_t	slGruntRepel[] =
{
	{ 
		tlGruntRepel,
		ARRAYSIZE ( tlGruntRepel ), 
		bits_COND_SEE_ENEMY			|
		bits_COND_NEW_ENEMY			|
		bits_COND_LIGHT_DAMAGE		|
		bits_COND_HEAVY_DAMAGE		|
		bits_COND_HEAR_SOUND,
		
		bits_SOUND_DANGER			|
		bits_SOUND_COMBAT			|
		bits_SOUND_PLAYER, 
		"Repel"
	},
};


//=========================================================
// repel 
//=========================================================
Task_t	tlGruntRepelAttack[] =
{
	{ TASK_STOP_MOVING,			(float)0		},
	{ TASK_FACE_ENEMY,			(float)0		},
	{ TASK_PLAY_SEQUENCE,		(float)ACT_FLY 	},
};

Schedule_t	slGruntRepelAttack[] =
{
	{ 
		tlGruntRepelAttack,
		ARRAYSIZE ( tlGruntRepelAttack ), 
		bits_COND_ENEMY_OCCLUDED,
		0,
		"Repel Attack"
	},
};

//=========================================================
// repel land
//=========================================================
Task_t	tlGruntRepelLand[] =
{
	{ TASK_STOP_MOVING,			(float)0		},
	{ TASK_PLAY_SEQUENCE,		(float)ACT_LAND	},
	{ TASK_GET_PATH_TO_LASTPOSITION,(float)0				},
	{ TASK_RUN_PATH,				(float)0				},
	{ TASK_WAIT_FOR_MOVEMENT,		(float)0				},
	{ TASK_CLEAR_LASTPOSITION,		(float)0				},
};

Schedule_t	slGruntRepelLand[] =
{
	{ 
		tlGruntRepelLand,
		ARRAYSIZE ( tlGruntRepelLand ), 
		bits_COND_SEE_ENEMY			|
		bits_COND_NEW_ENEMY			|
		bits_COND_LIGHT_DAMAGE		|
		bits_COND_HEAVY_DAMAGE		|
		bits_COND_HEAR_SOUND,
		
		bits_SOUND_DANGER			|
		bits_SOUND_COMBAT			|
		bits_SOUND_PLAYER, 
		"Repel Land"
	},
};

//=========================================================
// abaixar e esperar atrás da cobertura atual (barril, caixa, etc.)
//=========================================================
Task_t	tlGruntDuckAndCoverWait[] =
{
	{ TASK_STOP_MOVING,				(float)0			},
	{ TASK_GRUNT_SPEAK_SENTENCE,		(float)0			},
	{ TASK_SET_ACTIVITY,				(float)ACT_TWITCH	},
	{ TASK_WAIT,						(float)3			},
};

Schedule_t	slGruntDuckAndCoverWait[] =
{
	{
		tlGruntDuckAndCoverWait,
		ARRAYSIZE ( tlGruntDuckAndCoverWait ),
		bits_COND_NEW_ENEMY			|
		bits_COND_ENEMY_DEAD		|
		bits_COND_HEAVY_DAMAGE		|
		bits_COND_CROUCH_NOT_SAFE	| // termina se abaixar aqui parar de ser seguro
		bits_COND_HEAR_SOUND,

		bits_SOUND_DANGER,
		"DuckAndCover!"
	},
};

DEFINE_CUSTOM_SCHEDULES( CHGrunt )
{
	slGruntFail,
	slGruntCombatFail,
	slGruntVictoryDance,
	slGruntEstablishLineOfFire,
	slGruntFoundEnemy,
	slGruntCombatFace,
	slGruntSignalSuppress,
	slGruntSuppress,
	slGruntWaitInCover,
	slGruntTakeCover,
	slGruntGrenadeCover,
	slGruntTossGrenadeCover,
	slGruntTakeCoverFromBestSound,
	slGruntHideReload,
	slGruntSweep,
	slGruntRangeAttack1A,
	slGruntRangeAttack1B,
	slGruntRangeAttack2,
	slGruntRepel,
	slGruntRepelAttack,
	slGruntRepelLand,
	slGruntDuckAndCoverWait,
	slGruntEstablishLineOfFireBlind,
};

IMPLEMENT_CUSTOM_SCHEDULES( CHGrunt, CSquadMonster );

//=========================================================
// SetActivity 
//=========================================================
void CHGrunt :: SetActivity ( Activity NewActivity )
{
	int	iSequence = ACTIVITY_NOT_AVAILABLE;
	void *pmodel = GET_MODEL_PTR( ENT(pev) );

	switch ( NewActivity)
	{
	case ACT_RANGE_ATTACK1:
		// grunt is either shooting standing or shooting crouched
		if (HasWeapon( HGRUNT_9MMAR ))
		{
			if ( m_fStanding )
			{
				// get aimable sequence
				iSequence = LookupSequence( "standing_mp5" );
			}
			else
			{
				// get crouching shoot
				iSequence = LookupSequence( "crouching_mp5" );
			}
		}
		else
		{
			if ( m_fStanding )
			{
				// get aimable sequence
				iSequence = LookupSequence( "standing_shotgun" );
			}
			else
			{
				// get crouching shoot
				iSequence = LookupSequence( "crouching_shotgun" );
			}
		}
		break;
	case ACT_RANGE_ATTACK2:
		// grunt is going to a secondary long range attack. This may be a thrown 
		// grenade or fired grenade, we must determine which and pick proper sequence
		if ( HasWeapon( HGRUNT_HANDGRENADE ))
		{
			// get toss anim
			iSequence = LookupSequence( "throwgrenade" );
		}
		else
		{
			// get launch anim
			iSequence = LookupSequence( "launchgrenade" );
		}
		break;
	case ACT_RUN:
		if ( pev->health <= HGRUNT_LIMP_HEALTH )
		{
			// limp!
			iSequence = LookupActivity ( ACT_RUN_HURT );
		}
		else
		{
			iSequence = LookupActivity ( NewActivity );
		}
		break;
	case ACT_WALK:
		if ( pev->health <= HGRUNT_LIMP_HEALTH )
		{
			// limp!
			iSequence = LookupActivity ( ACT_WALK_HURT );
		}
		else
		{
			iSequence = LookupActivity ( NewActivity );
		}
		break;
	case ACT_IDLE:
		if ( m_MonsterState == MONSTERSTATE_COMBAT )
		{
			NewActivity = ACT_IDLE_ANGRY;
		}
		iSequence = LookupActivity ( NewActivity );
		break;
	default:
		iSequence = LookupActivity ( NewActivity );
		break;
	}
	
	m_Activity = NewActivity; // Go ahead and set this so it doesn't keep trying when the anim is not present

	// Set to the desired anim, or default anim if the desired is not present
	if ( iSequence > ACTIVITY_NOT_AVAILABLE )
	{
		if ( pev->sequence != iSequence || !m_fSequenceLoops )
		{
			pev->frame = 0;
		}

		pev->sequence		= iSequence;	// Set to the reset anim (if it's there)
		ResetSequenceInfo( );
		SetYawSpeed();
	}
	else
	{
		// Not available try to get default anim
		ALERT ( at_console, "%s has no sequence for act:%d\n", STRING(pev->classname), NewActivity );
		pev->sequence		= 0;	// Set to the reset anim (if it's there)
	}
}

//=========================================================
// Get Schedule!
//=========================================================
Schedule_t *CHGrunt :: GetSchedule( void )
{

	// clear old sentence
	m_iSentence = HGRUNT_SENT_NONE;

	// flying? If PRONE, barnacle has me. IF not, it's assumed I am rapelling. 
	if ( pev->movetype == MOVETYPE_FLY && m_MonsterState != MONSTERSTATE_PRONE )
	{
		if (pev->flags & FL_ONGROUND)
		{
			// just landed
			pev->movetype = MOVETYPE_STEP;
			return GetScheduleOfType ( SCHED_GRUNT_REPEL_LAND );
		}
		else
		{
			// repel down a rope, 
			if ( m_MonsterState == MONSTERSTATE_COMBAT )
				return GetScheduleOfType ( SCHED_GRUNT_REPEL_ATTACK );
			else
				return GetScheduleOfType ( SCHED_GRUNT_REPEL );
		}
	}

	// grunts place HIGH priority on running away from danger sounds.
	if ( HasConditions(bits_COND_HEAR_SOUND) )
	{
		CSound *pSound;
		pSound = PBestSound();

		ASSERT( pSound != NULL );
		if ( pSound)
		{
			if (pSound->m_iType & bits_SOUND_DANGER)
			{
				// dangerous sound nearby!
				
				//!!!KELLY - currently, this is the grunt's signal that a grenade has landed nearby,
				// and the grunt should find cover from the blast
				// good place for "SHIT!" or some other colorful verbal indicator of dismay.
				// It's not safe to play a verbal order here "Scatter", etc cause 
				// this may only affect a single individual in a squad. 
				
				if (FOkToSpeak())
				{
					SENTENCEG_PlayRndSz( ENT(pev), "HG_GREN", HGRUNT_SENTENCE_VOLUME, GRUNT_ATTN, 0, m_voicePitch);
					JustSpoke();
				}
				return GetScheduleOfType( SCHED_TAKE_COVER_FROM_BEST_SOUND );
			}
			/*
			if (!HasConditions( bits_COND_SEE_ENEMY ) && ( pSound->m_iType & (bits_SOUND_PLAYER | bits_SOUND_COMBAT) ))
			{
				MakeIdealYaw( pSound->m_vecOrigin );
			}
			*/
		}
	}
	switch	( m_MonsterState )
	{
	case MONSTERSTATE_COMBAT:
		{
// dead enemy
			if ( HasConditions( bits_COND_ENEMY_DEAD ) )
			{
				// call base class, all code to handle dead enemies is centralized there.
				return CBaseMonster :: GetSchedule();
			}

// new enemy
			if ( HasConditions(bits_COND_NEW_ENEMY) )
			{
				if ( InSquad() )
				{
					MySquadLeader()->m_fEnemyEluded = FALSE;

					if ( !IsLeader() )
					{
						return GetScheduleOfType ( SCHED_TAKE_COVER_FROM_ENEMY );
					}
					else 
					{
						//!!!KELLY - the leader of a squad of grunts has just seen the player or a 
						// monster and has made it the squad's enemy. You
						// can check pev->flags for FL_CLIENT to determine whether this is the player
						// or a monster. He's going to immediately start
						// firing, though. If you'd like, we can make an alternate "first sight" 
						// schedule where the leader plays a handsign anim
						// that gives us enough time to hear a short sentence or spoken command
						// before he starts pluggin away.
						if (FOkToSpeak())// && RANDOM_LONG(0,1))
						{
							if ((m_hEnemy != NULL) && m_hEnemy->IsPlayer())
								// player
								SENTENCEG_PlayRndSz( ENT(pev), "HG_ALERT", HGRUNT_SENTENCE_VOLUME, GRUNT_ATTN, 0, m_voicePitch);
							else if ((m_hEnemy != NULL) &&
									(m_hEnemy->Classify() != CLASS_PLAYER_ALLY) && 
									(m_hEnemy->Classify() != CLASS_HUMAN_PASSIVE) && 
									(m_hEnemy->Classify() != CLASS_MACHINE))
								// monster
								SENTENCEG_PlayRndSz( ENT(pev), "HG_MONST", HGRUNT_SENTENCE_VOLUME, GRUNT_ATTN, 0, m_voicePitch);

							JustSpoke();
						}
						
						if ( HasConditions ( bits_COND_CAN_RANGE_ATTACK1 ) )
						{
							return GetScheduleOfType ( SCHED_GRUNT_SUPPRESS );
						}
						else
						{
							return GetScheduleOfType ( SCHED_GRUNT_ESTABLISH_LINE_OF_FIRE );
						}
					}
				}
			}
// no ammo
			else if ( HasConditions ( bits_COND_NO_AMMO_LOADED ) )
			{
				// se dá pra ficar seguro só abaixando aqui mesmo, recarrega
				// no lugar em vez de correr atrás de outra cobertura
				if ( (m_afCapability & bits_CAP_CROUCH_COVER) && !HasConditions(bits_COND_CROUCH_NOT_SAFE) )
					return GetScheduleOfType ( SCHED_RELOAD );

				//!!!KELLY - this individual just realized he's out of bullet ammo.
				// He's going to try to find cover to run to and reload, but rarely, if
				// none is available, he'll drop and reload in the open here.
				return GetScheduleOfType ( SCHED_GRUNT_COVER_AND_RELOAD );
			}

// damaged just a little
			else if ( HasConditions( bits_COND_LIGHT_DAMAGE ) )
			{
				// 90% de chance de só abaixar onde já está, se a cobertura atual for segura
				if ( (m_afCapability & bits_CAP_CROUCH_COVER) && !HasConditions(bits_COND_CROUCH_NOT_SAFE) && m_hEnemy != NULL )
				{
					if ( RANDOM_LONG(0,99) <= 90 )
						return GetScheduleOfType( SCHED_GRUNT_DUCK_COVER_WAIT );
				}

				// if hurt:
				// 90% chance of taking cover
				// 10% chance of flinch.
				int iPercent = RANDOM_LONG(0,99);

				if ( iPercent <= 90 && m_hEnemy != NULL )
				{
					// only try to take cover if we actually have an enemy!

					//!!!KELLY - this grunt was hit and is going to run to cover.
					if (FOkToSpeak()) // && RANDOM_LONG(0,1))
					{
						//SENTENCEG_PlayRndSz( ENT(pev), "HG_COVER", HGRUNT_SENTENCE_VOLUME, GRUNT_ATTN, 0, m_voicePitch);
						m_iSentence = HGRUNT_SENT_COVER;
						//JustSpoke();
					}
					return GetScheduleOfType( SCHED_TAKE_COVER_FROM_ENEMY );
				}
				else
				{
					return GetScheduleOfType( SCHED_SMALL_FLINCH );
				}
			}
// can kick
			else if ( HasConditions ( bits_COND_CAN_MELEE_ATTACK1 ) )
			{
				return GetScheduleOfType ( SCHED_MELEE_ATTACK1 );
			}
// can grenade launch

			else if ( HasWeapon( HGRUNT_GRENADELAUNCHER ) && HasConditions ( bits_COND_CAN_RANGE_ATTACK2 ) && OccupySlot( bits_SLOTS_HGRUNT_GRENADE ) )
			{
				// shoot a grenade if you can
				return GetScheduleOfType( SCHED_RANGE_ATTACK2 );
			}
// can shoot
			else if ( HasConditions ( bits_COND_CAN_RANGE_ATTACK1 ) )
			{
				if ( InSquad() )
				{
					// if the enemy has eluded the squad and a squad member has just located the enemy
					// and the enemy does not see the squad member, issue a call to the squad to waste a 
					// little time and give the player a chance to turn.
					if ( MySquadLeader()->m_fEnemyEluded && !HasConditions ( bits_COND_ENEMY_FACING_ME ) )
					{
						MySquadLeader()->m_fEnemyEluded = FALSE;
						return GetScheduleOfType ( SCHED_GRUNT_FOUND_ENEMY );
					}
				}

				if ( OccupySlot ( bits_SLOTS_HGRUNT_ENGAGE ) )
				{
					// try to take an available ENGAGE slot
					return GetScheduleOfType( SCHED_RANGE_ATTACK1 );
				}
				else if ( HasConditions ( bits_COND_CAN_RANGE_ATTACK2 ) && OccupySlot( bits_SLOTS_HGRUNT_GRENADE ) )
				{
					// throw a grenade if can and no engage slots are available
					return GetScheduleOfType( SCHED_RANGE_ATTACK2 );
				}
				else
				{
					// hide!
					return GetScheduleOfType( SCHED_TAKE_COVER_FROM_ENEMY );
				}
			}
// can't see enemy
			else if ( HasConditions( bits_COND_ENEMY_OCCLUDED ) )
			{
				if ( HasConditions( bits_COND_CAN_RANGE_ATTACK2 ) && OccupySlot( bits_SLOTS_HGRUNT_GRENADE ) )
				{
					//!!!KELLY - this grunt is about to throw or fire a grenade at the player. Great place for "fire in the hole"  "frag out" etc
					if (FOkToSpeak())
					{
						SENTENCEG_PlayRndSz( ENT(pev), "HG_THROW", HGRUNT_SENTENCE_VOLUME, GRUNT_ATTN, 0, m_voicePitch);
						JustSpoke();
					}
					return GetScheduleOfType( SCHED_RANGE_ATTACK2 );
				}
				else if ( OccupySlot( bits_SLOTS_HGRUNT_ENGAGE ) )
				{
					//!!!KELLY - grunt cannot see the enemy and has just decided to 
					// charge the enemy's position. 
					if (FOkToSpeak())// && RANDOM_LONG(0,1))
					{
						//SENTENCEG_PlayRndSz( ENT(pev), "HG_CHARGE", HGRUNT_SENTENCE_VOLUME, GRUNT_ATTN, 0, m_voicePitch);
						m_iSentence = HGRUNT_SENT_CHARGE;
						//JustSpoke();
					}

					return GetScheduleOfType( SCHED_GRUNT_ESTABLISH_LINE_OF_FIRE );
				}
				else
				{
					//!!!KELLY - grunt is going to stay put for a couple seconds to see if
					// the enemy wanders back out into the open, or approaches the
					// grunt's covered position. Good place for a taunt, I guess?
					if (FOkToSpeak() && RANDOM_LONG(0,1))
					{
						SENTENCEG_PlayRndSz( ENT(pev), "HG_TAUNT", HGRUNT_SENTENCE_VOLUME, GRUNT_ATTN, 0, m_voicePitch);
						JustSpoke();
					}
					return GetScheduleOfType( SCHED_STANDOFF );
				}
			}
			
			if ( HasConditions( bits_COND_SEE_ENEMY ) && !HasConditions ( bits_COND_CAN_RANGE_ATTACK1 ) )
			{
				return GetScheduleOfType ( SCHED_GRUNT_ESTABLISH_LINE_OF_FIRE );
			}
		}
		break;
	case MONSTERSTATE_ALERT:
	case MONSTERSTATE_IDLE:
		{
			// sem patrulha configurada no mapa (pev->target vazio) e sem rota
			// em andamento: em vez de ficar parado que nem estátua, escolhe um
			// node aleatório por perto e vagueia até lá, pelo SCHED_IDLE_WALK
			// já existente (o mesmo que a patrulha via path_corner usa).
			//
			// cobre MONSTERSTATE_ALERT também — qualquer som de combate/perigo
			// por perto (tiro, granada) já joga o grunt de IDLE pra ALERT
			// (ver GetIdealState em monsterstate.cpp), e sem esse case aqui
			// ele nunca voltava a andar: ficava preso em SCHED_ALERT_STAND
			// da classe base, que não sabe vaguear, só ficar parado ou virar
			// pro som. Os mesmos gates abaixo blindam contra atropelar dano/
			// som recém-ouvido, que têm prioridade (cobertura, virar, etc.)
			if ( !FBitSet( pev->spawnflags, SF_GRUNT_NO_WANDER ) &&
				 FStringNull( pev->target ) &&
				 FRouteClear() &&
				 !HasConditions( bits_COND_HEAR_SOUND | bits_COND_LIGHT_DAMAGE | bits_COND_HEAVY_DAMAGE ) &&
				 WanderRandomly() )
			{
				return GetScheduleOfType( SCHED_IDLE_WALK );
			}
		}
		break;
	}

	// no special cases here, call the base class
	return CSquadMonster :: GetSchedule();
}

//=========================================================
//=========================================================
Schedule_t* CHGrunt :: GetScheduleOfType ( int Type ) 
{
	switch	( Type )
	{
	case SCHED_TAKE_COVER_FROM_ENEMY:
		{
			if ( InSquad() )
			{
				if ( g_iSkillLevel == SKILL_HARD && HasConditions( bits_COND_CAN_RANGE_ATTACK2 ) && OccupySlot( bits_SLOTS_HGRUNT_GRENADE ) )
				{
					if (FOkToSpeak())
					{
						SENTENCEG_PlayRndSz( ENT(pev), "HG_THROW", HGRUNT_SENTENCE_VOLUME, GRUNT_ATTN, 0, m_voicePitch);
						JustSpoke();
					}
					return slGruntTossGrenadeCover;
				}
				else
				{
					return &slGruntTakeCover[ 0 ];
				}
			}
			else
			{
				if ( RANDOM_LONG(0,1) )
				{
					return &slGruntTakeCover[ 0 ];
				}
				else
				{
					return &slGruntGrenadeCover[ 0 ];
				}
			}
		}
	case SCHED_TAKE_COVER_FROM_BEST_SOUND:
		{
			return &slGruntTakeCoverFromBestSound[ 0 ];
		}
	case SCHED_GRUNT_TAKECOVER_FAILED:
		{
			if ( HasConditions( bits_COND_CAN_RANGE_ATTACK1 ) && OccupySlot( bits_SLOTS_HGRUNT_ENGAGE ) )
			{
				return GetScheduleOfType( SCHED_RANGE_ATTACK1 );
			}

			return GetScheduleOfType ( SCHED_FAIL );
		}
		break;
	case SCHED_GRUNT_ELOF_FAIL:
		{
			// human grunt is unable to move to a position that allows him to attack the enemy.
			return GetScheduleOfType ( SCHED_TAKE_COVER_FROM_ENEMY );
		}
		break;
	case SCHED_GRUNT_ESTABLISH_LINE_OF_FIRE:
		{
			return &slGruntEstablishLineOfFire[ 0 ];
		}
		break;
	case SCHED_GRUNT_ELOF_BLIND:
		{
			return &slGruntEstablishLineOfFireBlind[ 0 ];
		}
		break;
	case SCHED_RANGE_ATTACK1:
		{
			// segue a recomendação do último CheckRangeAttack1: se ele achou
			// que só dá pra atirar agachado (ou só em pé), respeita isso;
			// só sorteia livremente quando as duas posições servem (0)
			switch ( m_iLastFireCheckResult )
			{
			case 1: // só agachado
				m_fStanding = FALSE;
				break;
			case 2: // só em pé
				m_fStanding = TRUE;
				break;
			case 0: // qualquer uma serve
			default:
				if (RANDOM_LONG(0,9) == 0)
					m_fStanding = RANDOM_LONG(0,1);
				break;
			}

			if (m_fStanding)
				return &slGruntRangeAttack1B[ 0 ];
			else
				return &slGruntRangeAttack1A[ 0 ];
		}
	case SCHED_RANGE_ATTACK2:
		{
			return &slGruntRangeAttack2[ 0 ];
		}
	case SCHED_COMBAT_FACE:
		{
			return &slGruntCombatFace[ 0 ];
		}
	case SCHED_GRUNT_WAIT_FACE_ENEMY:
		{
			return &slGruntWaitInCover[ 0 ];
		}
	case SCHED_GRUNT_SWEEP:
		{
			return &slGruntSweep[ 0 ];
		}
	case SCHED_GRUNT_COVER_AND_RELOAD:
		{
			return &slGruntHideReload[ 0 ];
		}
	case SCHED_GRUNT_DUCK_COVER_WAIT:
		{
			return &slGruntDuckAndCoverWait[ 0 ];
		}
	case SCHED_GRUNT_FOUND_ENEMY:
		{
			return &slGruntFoundEnemy[ 0 ];
		}
	case SCHED_VICTORY_DANCE:
		{
			if ( InSquad() )
			{
				if ( !IsLeader() )
				{
					return &slGruntFail[ 0 ];
				}
			}

			return &slGruntVictoryDance[ 0 ];
		}
	case SCHED_GRUNT_SUPPRESS:
		{
			if ( m_hEnemy->IsPlayer() && m_fFirstEncounter )
			{
				m_fFirstEncounter = FALSE;// after first encounter, leader won't issue handsigns anymore when he has a new enemy
				return &slGruntSignalSuppress[ 0 ];
			}
			else
			{
				return &slGruntSuppress[ 0 ];
			}
		}
	case SCHED_FAIL:
		{
			if ( m_hEnemy != NULL )
			{
				// grunt has an enemy, so pick a different default fail schedule most likely to help recover.
				return &slGruntCombatFail[ 0 ];
			}

			return &slGruntFail[ 0 ];
		}
	case SCHED_GRUNT_REPEL:
		{
			Vector vecVelocity = GetAbsVelocity();
			if (vecVelocity.z > -128)
			{
				vecVelocity.z -= 32;
				SetAbsVelocity( vecVelocity );
			}
			return &slGruntRepel[ 0 ];
		}
	case SCHED_GRUNT_REPEL_ATTACK:
		{
			Vector vecVelocity = GetAbsVelocity();
			if (vecVelocity.z > -128)
			{
				vecVelocity.z -= 32;
				SetAbsVelocity( vecVelocity );
			}
			return &slGruntRepelAttack[ 0 ];
		}
	case SCHED_GRUNT_REPEL_LAND:
		{
			return &slGruntRepelLand[ 0 ];
		}
	default:
		{
			return CSquadMonster :: GetScheduleOfType ( Type );
		}
	}
}


//=========================================================
// CHGruntRepel - when triggered, spawns a monster_human_grunt
// repelling down a line.
//=========================================================

LINK_ENTITY_TO_CLASS( monster_grunt_repel, CHGruntRepel );

BEGIN_DATADESC( CHGruntRepel )
	DEFINE_FIELD( m_iszWeaponScript, FIELD_STRING ),
END_DATADESC()

void CHGruntRepel::KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "weapon_script" ) )
	{
		m_iszWeaponScript = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
		BaseClass::KeyValue( pkvd );
}

void CHGruntRepel::Spawn( void )
{
	Precache( );
	pev->solid = SOLID_NOT;
}

void CHGruntRepel::Precache( void )
{
	UTIL_PrecacheOther( "monster_human_grunt" );
	m_iSpriteTexture = PRECACHE_MODEL( "sprites/rope.spr" );
}

void CHGruntRepel::Use ( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	TraceResult tr;
	UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + Vector( 0, 0, -4096.0), dont_ignore_monsters, ENT(pev), &tr);
	/*
	if ( tr.pHit && Instance( tr.pHit )->pev->solid != SOLID_BSP) 
		return NULL;
	*/

	CBaseEntity *pEntity = Create( "monster_human_grunt", GetAbsOrigin(), GetAbsAngles() );
	CBaseMonster *pGrunt = pEntity->MyMonsterPointer( );
	// RTN: repassa a arma de script do repel ao grunt criado
	CHGrunt *pScriptGrunt = dynamic_cast<CHGrunt *>( pEntity );
	if ( pScriptGrunt && !FStringNull( m_iszWeaponScript ) )
		pScriptGrunt->SetScriptWeapon( m_iszWeaponScript );
	pGrunt->pev->movetype = MOVETYPE_FLY;
	pGrunt->SetAbsVelocity( Vector( 0, 0, RANDOM_FLOAT( -196, -128 ) ));
	pGrunt->SetActivity( ACT_GLIDE );
	// UNDONE: position?
	pGrunt->m_vecLastPosition = tr.vecEndPos;

	CBeam *pBeam = CBeam::BeamCreate( "sprites/rope.spr", 10 );
	pBeam->PointEntInit( GetAbsOrigin() + Vector( 0, 0, 112 ), pGrunt->entindex() );
	pBeam->SetFlags( BEAM_FSOLID );
	pBeam->SetColor( 255, 255, 255 );
	pBeam->SetThink( &CBaseEntity::SUB_Remove );
	pBeam->pev->nextthink = gpGlobals->time + -4096.0 * tr.flFraction / pGrunt->GetAbsVelocity().z + 0.5;

	UTIL_Remove( this );
}



//=========================================================
// DEAD HGRUNT PROP
//=========================================================
void CDeadHGrunt::KeyValue( KeyValueData *pkvd )
{
	if (FStrEq(pkvd->szKeyName, "pose"))
	{
		m_iPose = atoi(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else 
		CBaseMonster::KeyValue( pkvd );
}

LINK_ENTITY_TO_CLASS( monster_hgrunt_dead, CDeadHGrunt );

//=========================================================
// ********** DeadHGrunt SPAWN **********
//=========================================================

char *CDeadHGrunt::m_szPoses[] = { "deadstomach", "deadside", "deadsitting" };

void CDeadHGrunt :: Spawn( void )
{
	PRECACHE_MODEL("models/hgrunt.mdl");
	SET_MODEL(ENT(pev), "models/hgrunt.mdl");

	pev->effects		= 0;
	pev->yaw_speed		= 8;
	pev->sequence		= 0;
	m_bloodColor		= BLOOD_COLOR_RED;

	pev->sequence = LookupSequence( m_szPoses[m_iPose] );

	if (pev->sequence == -1)
	{
		ALERT ( at_console, "Dead hgrunt with bad pose\n" );
	}

	// Corpses have less health
	pev->health			= 8;

	// map old bodies onto new bodies
	switch( pev->body )
	{
	case 0: // Grunt with Gun
		pev->body = 0;
		pev->skin = 0;
		SetBodygroup( HEAD_GROUP, HEAD_GRUNT );
		SetBodygroup( GUN_GROUP, GUN_MP5 );
		break;
	case 1: // Commander with Gun
		pev->body = 0;
		pev->skin = 0;
		SetBodygroup( HEAD_GROUP, HEAD_COMMANDER );
		SetBodygroup( GUN_GROUP, GUN_MP5 );
		break;
	case 2: // Grunt no Gun
		pev->body = 0;
		pev->skin = 0;
		SetBodygroup( HEAD_GROUP, HEAD_GRUNT );
		SetBodygroup( GUN_GROUP, GUN_NONE );
		break;
	case 3: // Commander no Gun
		pev->body = 0;
		pev->skin = 0;
		SetBodygroup( HEAD_GROUP, HEAD_COMMANDER );
		SetBodygroup( GUN_GROUP, GUN_NONE );
		break;
	}

	MonsterInitDead();
}

