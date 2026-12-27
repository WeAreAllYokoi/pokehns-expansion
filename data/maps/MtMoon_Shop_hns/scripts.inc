MtMoon_Shop_hns_MapScripts::
	.byte 0

MtMoon_Shop_EventScript_Lass::
	msgbox MtMoon_Shop_Text_GiftShopLass, MSGBOX_NPC
	end

MtMoon_Shop_EventScript_Clerk::
	lock
	faceplayer
	message gText_HowMayIServeYou
	waitmessage
	pokemart MtMoon_Shop_Pokemart
	msgbox gText_PleaseComeAgain, MSGBOX_DEFAULT
	release
	end

	.align 2
MtMoon_Shop_Pokemart:
	.4byte ITEM_MOON_STONE
	.4byte ITEM_POKE_DOLL
	.4byte ITEM_FRESH_WATER
	.4byte ITEM_SODA_POP
	.4byte ITEM_LEMONADE
	.4byte ITEM_REPEL
	.4byte ITEM_STRANGE_SOUVENIR
	.4byte ITEM_NONE
	release
	end

MtMoon_Shop_Text_GiftShopLass:
	.string "When the sun goes down, CLEFAIRY\n"
	.string "come out to play.$"

