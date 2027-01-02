/***
*	RTN: item_armorplate - pickup de uma placa de colete. Modelo w_armour.mdl
*	(a antiga "armadura" do item_battery, que agora recarrega energia).
***/
#include "item_armorplate.h"

LINK_ENTITY_TO_CLASS( item_armorplate, CItemArmorPlate );

void CItemArmorPlate::Spawn( void )
{
	Precache();
	if( pev->model )
		SET_MODEL( ENT( pev ), STRING( pev->model ));
	else
		SET_MODEL( ENT( pev ), "models/w_armour.mdl" );
	CItem::Spawn();
}

void CItemArmorPlate::Precache( void )
{
	if( pev->model )
		PRECACHE_MODEL( (char *)STRING( pev->model ));
	else
		PRECACHE_MODEL( "models/w_armour.mdl" );

	if( pev->noise )
		PRECACHE_SOUND( (char *)STRING( pev->noise ));
	else
		PRECACHE_SOUND( "items/gunpickup2.wav" );
}

BOOL CItemArmorPlate::MyTouch( CBasePlayer *pPlayer )
{
	if( pPlayer->pev->deadflag != DEAD_NO )
		return FALSE;

	if( !pPlayer->GiveArmorPlate( 1 ))
		return FALSE; // colete cheio: nao pega

	if( pev->noise )
		EMIT_SOUND( pPlayer->edict(), CHAN_ITEM, STRING( pev->noise ), 1, ATTN_NORM );
	else
		EMIT_SOUND( pPlayer->edict(), CHAN_ITEM, "items/gunpickup2.wav", 1, ATTN_NORM );

	MESSAGE_BEGIN( MSG_ONE, gmsgItemPickup, NULL, pPlayer->pev );
		WRITE_STRING( STRING( pev->classname ));
	MESSAGE_END();

	return TRUE;
}
