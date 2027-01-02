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
#include "item_battery.h"

LINK_ENTITY_TO_CLASS(item_battery, CItemBattery);

#define RTN_BATTERY_CHARGE	50	// pontos de energia (0..100) por bateria

void CItemBattery::Spawn( void )
{ 
	Precache( );
	if (pev->model)
		SET_MODEL(ENT(pev), STRING(pev->model)); //LRC
	else
		SET_MODEL(ENT(pev), "models/w_battery.mdl");  // RTN: energia (o colete agora e item_armorplate)
	CItem::Spawn( );
}

void CItemBattery::Precache( void )
{
	if (pev->model)
		PRECACHE_MODEL((char*)STRING(pev->model)); //LRC
	else
		PRECACHE_MODEL ("models/w_battery.mdl");

	if (pev->noise)
		PRECACHE_SOUND( (char*)STRING(pev->noise) ); //LRC
	else
		PRECACHE_SOUND( "items/gunpickup2.wav" );
}

// RTN: item_battery deixou de ser armadura (isso agora e o item_armorplate):
// recarrega ENERGIA - por ora a bateria da visao noturna (m_iNVGBattery, 0..100).
BOOL CItemBattery::MyTouch( CBasePlayer *pPlayer )
{
	if ( pPlayer->pev->deadflag != DEAD_NO )
		return FALSE;

	if ( !pPlayer->HasNVG() || pPlayer->m_iNVGBattery >= 100 )
		return FALSE;

	pPlayer->m_iNVGBattery = Q_min( 100, pPlayer->m_iNVGBattery + RTN_BATTERY_CHARGE );
	pPlayer->NVGSendState();

	if (pev->noise) EMIT_SOUND( pPlayer->edict(), CHAN_ITEM, STRING(pev->noise), 1, ATTN_NORM );
	else EMIT_SOUND( pPlayer->edict(), CHAN_ITEM, "items/gunpickup2.wav", 1, ATTN_NORM );

	MESSAGE_BEGIN( MSG_ONE, gmsgItemPickup, NULL, pPlayer->pev );
		WRITE_STRING( STRING(pev->classname) );
	MESSAGE_END();

	return TRUE;
}
