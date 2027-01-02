/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/

#ifndef GAME_H
#define GAME_H

extern void GameDLLInit( void );
extern void GameDLLShutdown( void );

extern cvar_t	displaysoundlist;

// multiplayer server rules
extern cvar_t	teamplay;
extern cvar_t	fraglimit;
extern cvar_t	timelimit;
extern cvar_t	friendlyfire;
extern cvar_t	falldamage;
extern cvar_t	weaponstay;
extern cvar_t	forcerespawn;
extern cvar_t	flashlight;
extern cvar_t	aimcrosshair;
extern cvar_t	decalfrequency;
extern cvar_t	teamlist;
extern cvar_t	teamoverride;
extern cvar_t	defaultteam;
extern cvar_t	allowmonsters;

// Engine Cvars
extern cvar_t	*g_psv_gravity;
extern cvar_t	*g_psv_aim;
extern cvar_t	*g_psv_stepsize;
extern cvar_t	*g_footsteps;
extern cvar_t	*g_debugdraw;	// novodex physics debug
extern cvar_t	*p_speeds;
extern cvar_t	*g_physdebug;	// quake physics debug
extern cvar_t	*g_allow_physx;
extern cvar_t	g_sync_physic;
extern cvar_t	rtn_debug_canuse;	// RTN: diagnostico da maozinha de interacao
extern cvar_t	rtn_nearmiss;		// RTN: tiro de raspao (bala de monstro passando perto do jogador)
extern cvar_t	rtn_nearmiss_dist;
extern cvar_t	rtn_nearmiss_shake;
extern cvar_t	rtn_nearmiss_volume;
// RTN: colete com placas (ver RTN_ArmorAbsorb em weapons.cpp)
extern cvar_t	rtn_armor_plate_hp;		// pontos de dano que uma placa absorve
extern cvar_t	rtn_armor_absorb_weak;	// fracao absorvida de tiro fraco
extern cvar_t	rtn_armor_absorb_strong;	// fracao absorvida de tiro forte
extern cvar_t	rtn_armor_pen_threshold;	// Penetration (ammodesc) >= isto conta como tiro forte
extern cvar_t	rtn_armor_strong_damage;	// dano de tiro >= isto conta como forte (penetra mais)
extern cvar_t	rtn_armor_start_plates;	// placas ao nascer
extern cvar_t	rtn_armor_max_plates;		// teto de placas

#endif		// GAME_H

