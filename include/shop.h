#ifndef GUARD_SHOP_H
#define GUARD_SHOP_H


void CreatePokemartMenu(const u16 *);
void CreateDecorationShop1Menu(const u16 *);
void CreateDecorationShop2Menu(const u16 *);
void CreatePokemartMenuWithMinPrice(const u16 *, u16 minPrice);
void CreateDynamicPokemartMenu(const u16 category);
void CB2_ExitSellMenu(void);

#endif // GUARD_SHOP_H
