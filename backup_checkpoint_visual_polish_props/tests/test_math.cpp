#include "TestFramework.h"

#include <limits>

#include "math/MathTypes.h"

PAW_TEST(Math_Vec2BasicOperationsAndSafeDivision) {
    const paw::Vec2 a(3.0f, 4.0f);
    const paw::Vec2 b(1.0f, -2.0f);

    const paw::Vec2 sum = a + b;
    PAW_EXPECT_NEAR(sum.x, 4.0f, 1e-5f);
    PAW_EXPECT_NEAR(sum.y, 2.0f, 1e-5f);

    const paw::Vec2 diff = a - b;
    PAW_EXPECT_NEAR(diff.x, 2.0f, 1e-5f);
    PAW_EXPECT_NEAR(diff.y, 6.0f, 1e-5f);

    const paw::Vec2 scaled = 2.5f * a;
    PAW_EXPECT_NEAR(scaled.x, 7.5f, 1e-5f);
    PAW_EXPECT_NEAR(scaled.y, 10.0f, 1e-5f);

    PAW_EXPECT_NEAR(paw::dot(a, b), -5.0f, 1e-5f);
    PAW_EXPECT_NEAR(a.length(), 5.0f, 1e-5f);
    PAW_EXPECT_NEAR(paw::distance(a, b), std::sqrt(40.0f), 1e-4f);

    const paw::Vec2 safeDiv = a / 0.0f;
    PAW_EXPECT_NEAR(safeDiv.x, 0.0f, 1e-6f);
    PAW_EXPECT_NEAR(safeDiv.y, 0.0f, 1e-6f);
}

PAW_TEST(Math_Vec3OperationsDotCrossAndDistance) {
    const paw::Vec3 xAxis(1.0f, 0.0f, 0.0f);
    const paw::Vec3 yAxis(0.0f, 1.0f, 0.0f);
    const paw::Vec3 zAxis = paw::cross(xAxis, yAxis);

    PAW_EXPECT_NEAR(zAxis.x, 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(zAxis.y, 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(zAxis.z, 1.0f, 1e-5f);

    const paw::Vec3 p1(1.0f, 2.0f, 3.0f);
    const paw::Vec3 p2(4.0f, 6.0f, 3.0f);
    PAW_EXPECT_NEAR(paw::distance(p1, p2), 5.0f, 1e-5f);
    PAW_EXPECT_NEAR(paw::dot(p1, p2), 25.0f, 1e-5f);

    const paw::Vec3 safeDiv = p1 / 0.0f;
    PAW_EXPECT_NEAR(safeDiv.x, 0.0f, 1e-6f);
    PAW_EXPECT_NEAR(safeDiv.y, 0.0f, 1e-6f);
    PAW_EXPECT_NEAR(safeDiv.z, 0.0f, 1e-6f);
}

PAW_TEST(Math_NormalizeNullAndValidVectors) {
    const paw::Vec2 null2(0.0f, 0.0f);
    const paw::Vec2 n2 = null2.normalized();
    PAW_EXPECT_NEAR(n2.x, 0.0f, 1e-6f);
    PAW_EXPECT_NEAR(n2.y, 0.0f, 1e-6f);

    const paw::Vec3 null3(0.0f, 0.0f, 0.0f);
    const paw::Vec3 n3 = null3.normalized();
    PAW_EXPECT_NEAR(n3.x, 0.0f, 1e-6f);
    PAW_EXPECT_NEAR(n3.y, 0.0f, 1e-6f);
    PAW_EXPECT_NEAR(n3.z, 0.0f, 1e-6f);

    const paw::Vec3 tiny(1e-9f, -1e-9f, 1e-9f);
    const paw::Vec3 nt = tiny.normalized();
    PAW_EXPECT_NEAR(nt.length(), 0.0f, 1e-6f);

    const paw::Vec3 v(3.0f, 0.0f, -4.0f);
    const paw::Vec3 nv = v.normalized();
    PAW_EXPECT_NEAR(nv.length(), 1.0f, 1e-5f);
    PAW_EXPECT_NEAR(nv.x, 0.6f, 1e-5f);
    PAW_EXPECT_NEAR(nv.z, -0.8f, 1e-5f);
}

PAW_TEST(Math_ClampLerpAndExpDamp) {
    PAW_EXPECT_NEAR(paw::clamp(-5.0f, 0.0f, 10.0f), 0.0f, 1e-6f);
    PAW_EXPECT_NEAR(paw::clamp(5.0f, 0.0f, 10.0f), 5.0f, 1e-6f);
    PAW_EXPECT_NEAR(paw::clamp(15.0f, 0.0f, 10.0f), 10.0f, 1e-6f);
    // Limites invertidos devem ser normalizados com seguranca
    PAW_EXPECT_NEAR(paw::clamp(15.0f, 10.0f, 0.0f), 10.0f, 1e-6f);
    PAW_EXPECT_NEAR(paw::clamp(-2.0f, 10.0f, 0.0f), 0.0f, 1e-6f);

    PAW_EXPECT_NEAR(paw::lerp(10.0f, 20.0f, 0.0f), 10.0f, 1e-6f);
    PAW_EXPECT_NEAR(paw::lerp(10.0f, 20.0f, 0.5f), 15.0f, 1e-6f);
    PAW_EXPECT_NEAR(paw::lerp(10.0f, 20.0f, 1.0f), 20.0f, 1e-6f);

    // Parametros invalidos em expDamp nao alteram o valor atual
    PAW_EXPECT_NEAR(paw::expDamp(2.0f, 10.0f, 8.0f, 0.0f), 2.0f, 1e-6f);
    PAW_EXPECT_NEAR(paw::expDamp(2.0f, 10.0f, 8.0f, -0.1f), 2.0f, 1e-6f);
    PAW_EXPECT_NEAR(paw::expDamp(2.0f, 10.0f, -5.0f, 0.1f), 2.0f, 1e-6f);
    PAW_EXPECT_NEAR(paw::expDamp(2.0f, 10.0f, 8.0f, std::numeric_limits<float>::quiet_NaN()), 2.0f, 1e-6f);

    // Independencia de taxa de quadros: 1 passo de 0.1s == 2 passos de 0.05s
    const float singleStep = paw::expDamp(0.0f, 10.0f, 12.0f, 0.1f);
    float twoSteps = paw::expDamp(0.0f, 10.0f, 12.0f, 0.05f);
    twoSteps = paw::expDamp(twoSteps, 10.0f, 12.0f, 0.05f);
    PAW_EXPECT_NEAR(singleStep, twoSteps, 1e-5f);
}

PAW_TEST(Math_AABBIntersectionsSeparatedAndBoundaryTouch) {
    const paw::AABB a(paw::Vec3(0.0f, 0.0f, 0.0f), paw::Vec3(2.0f, 2.0f, 2.0f));
    const paw::AABB overlapping(paw::Vec3(1.0f, 1.0f, 1.0f), paw::Vec3(3.0f, 3.0f, 3.0f));
    const paw::AABB sepX(paw::Vec3(2.1f, 0.0f, 0.0f), paw::Vec3(4.0f, 2.0f, 2.0f));
    const paw::AABB sepY(paw::Vec3(0.0f, 2.1f, 0.0f), paw::Vec3(2.0f, 4.0f, 2.0f));
    const paw::AABB sepZ(paw::Vec3(0.0f, 0.0f, -2.5f), paw::Vec3(2.0f, 2.0f, -0.1f));

    PAW_EXPECT_TRUE(paw::intersects(a, overlapping));
    PAW_EXPECT_FALSE(paw::intersects(a, sepX));
    PAW_EXPECT_FALSE(paw::intersects(a, sepY));
    PAW_EXPECT_FALSE(paw::intersects(a, sepZ));

    // Contato exato nas fronteiras (face, aresta e vertice)
    const paw::AABB touchFaceX(paw::Vec3(2.0f, 0.0f, 0.0f), paw::Vec3(4.0f, 2.0f, 2.0f));
    const paw::AABB touchCorner(paw::Vec3(2.0f, 2.0f, 2.0f), paw::Vec3(3.0f, 3.0f, 3.0f));
    PAW_EXPECT_TRUE(paw::intersects(a, touchFaceX));
    PAW_EXPECT_TRUE(paw::intersects(a, touchCorner));

    // Construcao segura com limites invertidos ou extensoes negativas
    const paw::AABB fromReversed = paw::AABB::fromMinMax(paw::Vec3(5.0f, 5.0f, 5.0f), paw::Vec3(1.0f, 1.0f, 1.0f));
    PAW_EXPECT_TRUE(fromReversed.isValid());
    PAW_EXPECT_TRUE(paw::intersects(a, fromReversed));

    const paw::AABB fromNegExt = paw::AABB::fromCenterExtents(paw::Vec3(1.0f, 1.0f, 1.0f), paw::Vec3(-0.5f, -0.5f, -0.5f));
    PAW_EXPECT_TRUE(fromNegExt.isValid());
    PAW_EXPECT_TRUE(paw::intersects(a, fromNegExt));
}
