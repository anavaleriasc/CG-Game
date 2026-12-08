#pragma once

#include "math/MathTypes.h"

namespace paw {

// Paleta cromatica centralizada para ambiente estilizado cartoon de fim de tarde (ZERO OpenGL).
// Referencia base: bairro residencial acolhedor com materiais predominantemente foscos e contraste
// preservado para obstaculos, biscoitos, rampas, trampolins e personagens.
struct EnvironmentPalette {
    // Terreno e vegetacao
    Vec3 grassPrimary;      // #91B36B
    Vec3 grassSecondary;    // #A1BC7C
    Vec3 foliageDark;       // #537F48
    Vec3 foliageLight;      // #83A65D
    Vec3 asphalt;           // #64666F
    Vec3 gutter;            // #575962
    Vec3 sidewalk;          // #D7CEC0
    Vec3 curb;              // #B7AEA1
    Vec3 earth;             // #A58C70
    Vec3 wood;              // #96765C
    Vec3 fenceWarmWhite;    // #E8E1D5
    Vec3 drivewayStone;     // #C8BDB0

    // Marcacoes da pista
    Vec3 laneMarking;       // #F3EBD9
    Vec3 shoulderLine;      // #EED584

    // Ceu, sol e atmosfera de fim de tarde
    Vec3 skyTop;            // #83B8DE
    Vec3 skyMid;            // #B9DAEC
    Vec3 skyHorizon;        // #F6DFC3
    Vec3 sunColor;          // #FFE2B0
    Vec3 sunGlow;           // #FFF0D2
    Vec3 fogColor;          // Mistura quente proxima ao horizonte

    // Iluminacao global (sol quente diagonal + preenchimento frio suave)
    Vec3 globalAmbient;
    Vec3 sunDiffuse;
    Vec3 sunAmbient;
    Vec3 sunSpecular;
    Vec3 fillDiffuse;
    Vec3 fillAmbient;

    // Sombras suaves (azul-ardosia suave, nunca preto absoluto)
    Vec3 shadowTint;

    // Camadas de horizonte distante (colinas, arvores e casario simplificado)
    Vec3 farHillNear;
    Vec3 farHillMid;
    Vec3 farHillFar;
    Vec3 farSilhouetteWall;
    Vec3 farSilhouetteRoof;
};

inline EnvironmentPalette makeCozyAfternoonPalette() {
    EnvironmentPalette p;
    p.grassPrimary      = Vec3(0.357f, 0.502f, 0.263f); // #5B8043 (gramado verde mais escuro e rico)
    p.grassSecondary    = Vec3(0.420f, 0.557f, 0.310f); // #6B8E4F
    p.foliageDark       = Vec3(0.265f, 0.428f, 0.228f); // #446D3A (sebes e vegetacao escura)
    p.foliageLight      = Vec3(0.455f, 0.600f, 0.325f); // #749953
    p.asphalt           = Vec3(0.392f, 0.400f, 0.435f); // #64666F
    p.gutter            = Vec3(0.335f, 0.342f, 0.375f);
    p.sidewalk          = Vec3(0.843f, 0.808f, 0.753f); // #D7CEC0
    p.curb              = Vec3(0.718f, 0.682f, 0.631f); // #B7AEA1
    p.earth             = Vec3(0.647f, 0.549f, 0.439f); // #A58C70
    p.wood              = Vec3(0.588f, 0.463f, 0.361f); // #96765C
    p.fenceWarmWhite    = Vec3(0.905f, 0.875f, 0.825f);
    p.drivewayStone     = Vec3(0.785f, 0.742f, 0.688f);

    p.laneMarking       = Vec3(0.953f, 0.922f, 0.851f); // #F3EBD9
    p.shoulderLine      = Vec3(0.930f, 0.835f, 0.518f);

    p.skyTop            = Vec3(0.514f, 0.722f, 0.871f); // #83B8DE
    p.skyMid            = Vec3(0.725f, 0.855f, 0.925f); // #B9DAEC
    p.skyHorizon        = Vec3(0.965f, 0.875f, 0.765f); // #F6DFC3
    p.sunColor          = Vec3(1.000f, 0.886f, 0.690f); // #FFE2B0
    p.sunGlow           = Vec3(1.000f, 0.940f, 0.820f);
    p.fogColor          = Vec3(0.905f, 0.855f, 0.790f);

    // Calibracao sem estouro de branco em superficies horizontais (soma vertical ~0.88 <= 1.0)
    p.globalAmbient     = Vec3(0.17f, 0.19f, 0.24f);
    p.sunDiffuse        = Vec3(0.88f, 0.78f, 0.60f);
    p.sunAmbient        = Vec3(0.05f, 0.05f, 0.04f);
    p.sunSpecular       = Vec3(0.32f, 0.28f, 0.21f);
    p.fillDiffuse       = Vec3(0.16f, 0.23f, 0.34f);
    p.fillAmbient       = Vec3(0.02f, 0.03f, 0.05f);

    p.shadowTint        = Vec3(0.11f, 0.13f, 0.21f);

    p.farHillNear       = Vec3(0.35f, 0.49f, 0.29f);
    p.farHillMid        = Vec3(0.47f, 0.60f, 0.43f);
    p.farHillFar        = Vec3(0.66f, 0.73f, 0.65f);
    p.farSilhouetteWall = Vec3(0.82f, 0.78f, 0.74f);
    p.farSilhouetteRoof = Vec3(0.68f, 0.56f, 0.52f);
    return p;
}

} // namespace paw
