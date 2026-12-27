#ifndef GUARD_REGIONS_H
#define GUARD_REGIONS_H

#include "global.h"
#include "constants/regions.h"
#include "constants/region_map_sections.h"

enum KantoSubRegion GetKantoSubregion(u32 mapSecId);
extern const u8 gMapSectionRegions[];
// The region of an added section (FIRST_ADDED_MAPSEC and up): its row's, or Hoenn.
enum Region GetAddedMapSecRegion(u32 mapSecId);

SHARED_INLINE enum Region GetRegionForSectionId(u32 sectionId)
{
    if (sectionId >= FIRST_ADDED_MAPSEC)
        return GetAddedMapSecRegion(sectionId);
#if IS_HNS
    // Must precede the Johto test: the Hisui mapsecs sit inside the Johto range.
    if (sectionId >= HISUI_MAPSEC_START && sectionId <= HISUI_MAPSEC_END)
        return REGION_HISUI;
    if (sectionId >= JOHTO_MAPSEC_START && sectionId <= JOHTO_MAPSEC_END)
        return REGION_JOHTO;
    if (sectionId >= KANTO_MAPSEC_START && sectionId <= KANTO_MAPSEC_END)
        return REGION_KANTO;
    if (sectionId >= ALOLA_MAPSEC_START && sectionId <= ALOLA_MAPSEC_END)
        return REGION_ALOLA;
    return REGION_HOENN;
#else
    if (sectionId < MAPSEC_COUNT && gMapSectionRegions[sectionId] != REGION_NONE)
        return gMapSectionRegions[sectionId];
    if (sectionId >= KANTO_MAPSEC_START && sectionId < MAPSEC_SPECIAL_AREA)
        return REGION_KANTO;
    return REGION_HOENN;
#endif
}

SHARED_INLINE enum Region GetCurrentRegion(void)
{
    return GetRegionForSectionId(gMapHeader.regionMapSectionId);
}

#endif // GUARD_REGIONS_H
