/***
*	RTN: item_armorplate - uma placa de colete (ver RTN_ArmorAbsorb em weapons.cpp).
***/
#pragma once

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "player.h"
#include "items.h"
#include "user_messages.h"

class CItemArmorPlate : public CItem
{
	void Spawn( void );
	void Precache( void );
	BOOL MyTouch( CBasePlayer *pPlayer );
};
