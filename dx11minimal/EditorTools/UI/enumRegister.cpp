#include "enumRegister.h"
#include "../../Engine/Render/renderCompress.h"
#include "../../Engine/Physic/Collision/CollisionGroup.h"
#include "../../Engine/BasicComponents/Transform2D.h"
#include "../../Engine/Render/ParticleEmitter.h"
#include "../../Engine/UI/cornerType.h"


std::unordered_map<std::string, std::vector<enumRegister::EnumOption>> enumRegister::enumMap;


void enumRegister::InitEnumRegister()
{
    static bool initialized = false;
    if (initialized) return;
    initialized = true;

    // 1. Для PointCloud::compress (подставьте ваши реальные значения из RenderCompress)
    enumMap["compress"] = {
        { static_cast<int>(RenderCompress::none), "None" },
        { static_cast<int>(RenderCompress::x2),   "x2" },
        { static_cast<int>(RenderCompress::x4),   "x4" },
        { static_cast<int>(RenderCompress::x8),   "x8" },
        { static_cast<int>(RenderCompress::x16),  "x16" },
    };

    // 2. Для Collider::collisionGroup (подставьте ваши реальные значения из CollisionFilter::Group)
    enumMap["collisionGroup"] = {
        { static_cast<int>(CollisionFilter::Group::Projectile), "Projectile" },
        { static_cast<int>(CollisionFilter::Group::Player),     "Player" },
        { static_cast<int>(CollisionFilter::Group::Enemy),      "Enemy" },
        { static_cast<int>(CollisionFilter::Group::PlayerRay),  "PlayerRay" },
        { static_cast<int>(CollisionFilter::Group::HardBody),   "HardBody" },
    };

    // 3. Для Transform2D::ratio (ScreenAspectRatio)
    enumMap["ratio"] = {
        { static_cast<int>(ScreenAspectRatio::XY), "XY" },
        { static_cast<int>(ScreenAspectRatio::YX), "YX" },
        { static_cast<int>(ScreenAspectRatio::XX), "XX" },
        { static_cast<int>(ScreenAspectRatio::YY), "YY" },
    };

    // Для ParticleEmitter::emitDirection(EmitDirection)
    enumMap["emitDirection"] = {
        { static_cast<int>(EmitDirection::Front),  "Front" },
        { static_cast<int>(EmitDirection::Back),   "Back" },
        { static_cast<int>(EmitDirection::Right),  "Right" },
        { static_cast<int>(EmitDirection::Left),   "Left" },
        { static_cast<int>(EmitDirection::Up),     "Up" },
        { static_cast<int>(EmitDirection::Bottom), "Bottom" },
    };

    // Для UI (cornerType)
    enumMap["cornerType"] = {
        { static_cast<int>(CornerType::Strict),  "Strict" },
        { static_cast<int>(CornerType::Smooth),   "Smooth" },
    };
}