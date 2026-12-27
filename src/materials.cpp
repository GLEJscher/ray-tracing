#include "scene.h"
#include "textures.h"

const MaterialInfo& materialInfo(int m) {
    static const MaterialInfo table[MAT_COUNT] = {
        // 질감, 정면 반사율, 요철, 거칠기 배율, 금속, 얼룩
        /* ASPHALT  */ {TEX_ASPHALT, 0.04f, 1.0f, 1.0f, false, 0.5f},
        /* BRICK    */ {TEX_BRICK, 0.03f, 1.0f, 1.0f, false, 1.0f},
        /* CONCRETE */ {TEX_CONCRETE, 0.03f, 1.0f, 1.0f, false, 1.0f},
        /* WINDOWS  */ {TEX_CONCRETE, 0.03f, 1.0f, 1.0f, false, 0.6f},
        /* PAINT    */ {TEX_PAINT, 0.04f, 1.0f, 1.0f, false, 0.5f},
        /* METAL    */ {TEX_STEEL, 0.6f, 0.6f, 1.0f, true, 0.3f},
        /* MIRROR   */ {TEX_STEEL, 0.9f, 0.0f, 0.0f, true, 0.0f},
        /* GLASS    */ {TEX_STEEL, 0.04f, 0.0f, 0.0f, false, 0.0f},
        /* AIRCON   */ {TEX_PAINT, 0.04f, 0.6f, 1.0f, false, 0.7f},
        /* SHUTTER  */ {TEX_PAINT, 0.5f, 0.8f, 1.0f, true, 0.8f},
        /* TERRAZZO */ {TEX_TERRAZZO, 0.045f, 1.0f, 1.0f, false, 0.35f},
        /* TILE     */ {TEX_TILE, 0.045f, 1.0f, 1.0f, false, 0.5f},
        /* WOOD     */ {TEX_WOOD, 0.03f, 1.0f, 1.0f, false, 0.4f},
        /* STONE    */ {TEX_GRANITE, 0.03f, 1.0f, 1.0f, false, 0.8f},
        /* FOLIAGE  */ {TEX_CARDS, 0.0f, 0.0f, 1.0f, false, 0.0f},
        /* GARDEN   */ {TEX_GRASS, 0.0f, 1.0f, 1.0f, false, 0.7f},
        /* GRAVEL   */ {TEX_GRAVEL, 0.0f, 1.0f, 1.0f, false, 0.6f},
        /* PLASTER  */ {TEX_PLASTER, 0.03f, 1.0f, 1.0f, false, 1.0f},
        /* PANE     */ {TEX_PAINT, 0.05f, 0.0f, 1.0f, false, 0.3f},
        /* ROOF     */ {TEX_ROOF, 0.04f, 1.0f, 1.0f, false, 0.6f},
        /* FABRIC   */ {TEX_FABRIC, 0.03f, 1.0f, 1.0f, false, 0.5f},
        /* BARK     */ {TEX_BARK, 0.0f, 1.0f, 1.0f, false, 0.3f},
        /* ROCK     */ {TEX_ROCK, 0.02f, 1.0f, 1.0f, false, 0.4f},
        /* PAVER    */ {TEX_PAVER, 0.03f, 1.0f, 1.0f, false, 0.7f},
        /* TACTILE  */ {TEX_TACTILE, 0.04f, 1.0f, 1.0f, false, 0.5f},
        /* POSTER   */ {TEX_PAINT, 0.04f, 0.3f, 1.0f, false, 0.4f},
        /* HILL     */ {TEX_GRASS, 0.0f, 0.0f, 1.0f, false, 0.0f},
        /* GRATE    */ {TEX_PAINT, 0.5f, 0.5f, 1.0f, true, 0.6f},
    };
    return table[m < MAT_COUNT ? m : MAT_PAINT];
}