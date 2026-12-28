#include "serializer.h"
#include "../../ecsHeaders.h"

using namespace std;
using json = nlohmann::json;

//////////////////////////////////////////////////////////////////////////////////

unordered_map<string, function<json(Component*)>> serializer::components;

void serializer::Initialize() {

    //BASIC COMPONENTS

    components[typeid(Transform).name()] = [](Component* comp) {
        auto* c = static_cast<Transform*>(comp);
        json j = *c;
        j["type"] = typeid(Transform).name();
        return j;
        };

    components[typeid(Transform2D).name()] = [](Component* comp) {
        auto* c = static_cast<Transform2D*>(comp);
        json j = *c;
        j["type"] = typeid(Transform2D).name();
        return j;
        };

    //PHYSIC

    components[typeid(PhysicBody).name()] = [](Component* comp) {
        auto* c = static_cast<PhysicBody*>(comp);
        json j = *c;
        j["type"] = typeid(PhysicBody).name();
        return j;
        };

    components[typeid(RotatingBody).name()] = [](Component* comp) {
        auto* c = static_cast<RotatingBody*>(comp);
        json j = *c;
        j["type"] = typeid(RotatingBody).name();
        return j;
        };

    components[typeid(SphereCollider).name()] = [](Component* comp) {
        auto* c = static_cast<SphereCollider*>(comp);
        json j = *c;
        j["type"] = typeid(SphereCollider).name();
        return j;
        };

    components[typeid(PlaneCollider).name()] = [](Component* comp) {
        auto* c = static_cast<PlaneCollider*>(comp);
        json j = *c;
        j["type"] = typeid(PlaneCollider).name();
        return j;
        };

    components[typeid(MeshCollider).name()] = [](Component* comp) {
        auto* c = static_cast<MeshCollider*>(comp);
        json j = *c;
        j["type"] = typeid(MeshCollider).name();
        return j;
        };

    components[typeid(GravityPoint).name()] = [](Component* comp) {
        auto* c = static_cast<GravityPoint*>(comp);
        json j = *c;
        j["type"] = typeid(GravityPoint).name();
        return j;
        };

    // DELAYED DESTROY

    components[typeid(DelayedDestroy).name()] = [](Component* comp) {
        auto* c = static_cast<DelayedDestroy*>(comp);
        json j = *c;
        j["type"] = typeid(DelayedDestroy).name();
        return j;
        };

    // COMBAT

    components[typeid(Health).name()] = [](Component* comp) {
        auto* c = static_cast<Health*>(comp);
        json j = *c;
        j["type"] = typeid(Health).name();
        return j;
        };

    components[typeid(SingleDamager).name()] = [](Component* comp) {
        auto* c = static_cast<SingleDamager*>(comp);
        json j = *c;
        j["type"] = typeid(SingleDamager).name();
        return j;
        };

    components[typeid(MultiDamager).name()] = [](Component* comp) {
        auto* c = static_cast<MultiDamager*>(comp);
        json j = *c;
        j["type"] = typeid(MultiDamager).name();
        return j;
        };

    components[typeid(RayDamager).name()] = [](Component* comp) {
        auto* c = static_cast<RayDamager*>(comp);
        json j = *c;
        j["type"] = typeid(RayDamager).name();
        return j;
        };

    components[typeid(DamageBlocker).name()] = [](Component* comp) {
        auto* c = static_cast<DamageBlocker*>(comp);
        json j = *c;
        j["type"] = typeid(DamageBlocker).name();
        return j;
        };

    // SOUND

    components[typeid(SoundPlayer).name()] = [](Component* comp) {
        auto* c = static_cast<SoundPlayer*>(comp);
        json j = *c;
        j["type"] = typeid(SoundPlayer).name();
        return j;
        };

    // RENDER

    components[typeid(Star).name()] = [](Component* comp) {
        auto* c = static_cast<Star*>(comp);
        json j = *c;
        j["type"] = typeid(Star).name();
        return j;
        };

    components[typeid(SpriteCluster).name()] = [](Component* comp) {
        auto* c = static_cast<SpriteCluster*>(comp);
        json j = *c;
        j["type"] = typeid(SpriteCluster).name();
        return j;
        };

    components[typeid(PointCloud).name()] = [](Component* comp) {
        auto* c = static_cast<PointCloud*>(comp);
        json j = *c;
        j["type"] = typeid(PointCloud).name();
        return j;
        };

    components[typeid(Constellation).name()] = [](Component* comp) {
        auto* c = static_cast<Constellation*>(comp);
        json j = *c;
        j["type"] = typeid(Constellation).name();
        return j;
        };

    components[typeid(Beam).name()] = [](Component* comp) {
        auto* c = static_cast<Beam*>(comp);
        json j = *c;
        j["type"] = typeid(Beam).name();
        return j;
        };

    components[typeid(StarClay).name()] = [](Component* comp) {
        auto* c = static_cast<StarClay*>(comp);
        json j = *c;
        j["type"] = typeid(StarClay).name();
        return j;
        };

    components[typeid(ParticleEmitter).name()] = [](Component* comp) {
        auto* c = static_cast<ParticleEmitter*>(comp);
        json j = *c;
        j["type"] = typeid(ParticleEmitter).name();
        return j;
        };

    components[typeid(Nebula).name()] = [](Component* comp) {
        auto* c = static_cast<Nebula*>(comp);
        json j = *c;
        j["type"] = typeid(Nebula).name();
        return j;
        };

    components[typeid(Mesh).name()] = [](Component* comp) {
        auto* c = static_cast<Mesh*>(comp);
        json j = *c;
        j["type"] = typeid(Mesh).name();
        return j;
        };

    // UI

    components[typeid(Rect).name()] = [](Component* comp) {
        auto* c = static_cast<Rect*>(comp);
        json j = *c;
        j["type"] = typeid(Rect).name();
        return j;
        };

    components[typeid(Button).name()] = [](Component* comp) {
        auto* c = static_cast<Button*>(comp);
        json j = *c;
        j["type"] = typeid(Button).name();
        return j;
        };

    components[typeid(ImageLabel).name()] = [](Component* comp) {
        auto* c = static_cast<ImageLabel*>(comp);
        json j = *c;
        j["type"] = typeid(ImageLabel).name();
        return j;
        };
}

//////////////////////////////////////////////////////////////////////////////////

unordered_map<string, function<void(Entity*, const json&)>> deserializer::components;

void deserializer::Initialize() {

    //BASIC COMPONENTS

    components[typeid(Transform).name()] = [](Entity* entity, const json& data) {
        Transform* c = entity->AddComponent<Transform>();
        *c = data.get<Transform>();
        };

    components[typeid(Transform2D).name()] = [](Entity* entity, const json& data) {
        Transform2D* c = entity->AddComponent<Transform2D>();
        *c = data.get<Transform2D>();
        };

    //PHYSIC

    components[typeid(PhysicBody).name()] = [](Entity* entity, const json& data) {
        PhysicBody* c = entity->AddComponent<PhysicBody>();
        *c = data.get<PhysicBody>();
        };

    components[typeid(RotatingBody).name()] = [](Entity* entity, const json& data) {
        RotatingBody* c = entity->AddComponent<RotatingBody>();
        *c = data.get<RotatingBody>();
        };

    components[typeid(SphereCollider).name()] = [](Entity* entity, const json& data) {
        SphereCollider* c = entity->AddComponent<SphereCollider>();
        *c = data.get<SphereCollider>();
        };

    components[typeid(PlaneCollider).name()] = [](Entity* entity, const json& data) {
        PlaneCollider* c = entity->AddComponent<PlaneCollider>();
        *c = data.get<PlaneCollider>();
        };

    components[typeid(MeshCollider).name()] = [](Entity* entity, const json& data) {
        MeshCollider* c = entity->AddComponent<MeshCollider>();
        *c = data.get<MeshCollider>();
        };

    components[typeid(GravityPoint).name()] = [](Entity* entity, const json& data) {
        GravityPoint* c = entity->AddComponent<GravityPoint>();
        *c = data.get<GravityPoint>();
        };

    // DELAYED DESTROY

    components[typeid(DelayedDestroy).name()] = [](Entity* entity, const json& data) {
        DelayedDestroy* c = entity->AddComponent<DelayedDestroy>();
        *c = data.get<DelayedDestroy>();
        };

    // COMBAT

    components[typeid(Health).name()] = [](Entity* entity, const json& data) {
        Health* c = entity->AddComponent<Health>();
        *c = data.get<Health>();
        };

    components[typeid(SingleDamager).name()] = [](Entity* entity, const json& data) {
        SingleDamager* c = entity->AddComponent<SingleDamager>();
        *c = data.get<SingleDamager>();
        };

    components[typeid(MultiDamager).name()] = [](Entity* entity, const json& data) {
        MultiDamager* c = entity->AddComponent<MultiDamager>();
        *c = data.get<MultiDamager>();
        };

    components[typeid(RayDamager).name()] = [](Entity* entity, const json& data) {
        RayDamager* c = entity->AddComponent<RayDamager>();
        *c = data.get<RayDamager>();
        };

    components[typeid(DamageBlocker).name()] = [](Entity* entity, const json& data) {
        DamageBlocker* c = entity->AddComponent<DamageBlocker>();
        *c = data.get<DamageBlocker>();
        };
    
    // SOUND

    components[typeid(SoundPlayer).name()] = [](Entity* entity, const json& data) {
        SoundPlayer* c = entity->AddComponent<SoundPlayer>();
        *c = data.get<SoundPlayer>();
        };

    // RENDER

    components[typeid(Star).name()] = [](Entity* entity, const json& data) {
        Star* c = entity->AddComponent<Star>();
        *c = data.get<Star>();
        };

    components[typeid(SpriteCluster).name()] = [](Entity* entity, const json& data) {
        SpriteCluster* c = entity->AddComponent<SpriteCluster>();
        *c = data.get<SpriteCluster>();
        };

    components[typeid(PointCloud).name()] = [](Entity* entity, const json& data) {
        PointCloud* c = entity->AddComponent<PointCloud>();
        *c = data.get<PointCloud>();
        };

    components[typeid(Constellation).name()] = [](Entity* entity, const json& data) {
        Constellation* c = entity->AddComponent<Constellation>();
        *c = data.get<Constellation>();
        };

    components[typeid(Beam).name()] = [](Entity* entity, const json& data) {
        Beam* c = entity->AddComponent<Beam>();
        *c = data.get<Beam>();
        };

    components[typeid(StarClay).name()] = [](Entity* entity, const json& data) {
        StarClay* c = entity->AddComponent<StarClay>();
        *c = data.get<StarClay>();
        };

    components[typeid(ParticleEmitter).name()] = [](Entity* entity, const json& data) {
        ParticleEmitter* c = entity->AddComponent<ParticleEmitter>();
        *c = data.get<ParticleEmitter>();
        };

    components[typeid(Nebula).name()] = [](Entity* entity, const json& data) {
        Nebula* c = entity->AddComponent<Nebula>();
        *c = data.get<Nebula>();
        };

    components[typeid(Mesh).name()] = [](Entity* entity, const json& data) {
        Mesh* c = entity->AddComponent<Mesh>();
        *c = data.get<Mesh>();
        };

    // UI

    components[typeid(Rect).name()] = [](Entity* entity, const json& data) {
        Rect* c = entity->AddComponent<Rect>();
        *c = data.get<Rect>();
        };

    components[typeid(Button).name()] = [](Entity* entity, const json& data) {
        Button* c = entity->AddComponent<Button>();
        *c = data.get<Button>();
        };

    components[typeid(ImageLabel).name()] = [](Entity* entity, const json& data) {
        ImageLabel* c = entity->AddComponent<ImageLabel>();
        *c = data.get<ImageLabel>();
        };
}

//////////////////////////////////////////////////////////////////////////////////

unordered_map<string, function<void(Component*, const nlohmann::json&)>> updater::components;

void updater::Initialize() {
    components[typeid(Transform).name()] = [](Component* comp, const json& data) { *static_cast<Transform*>(comp) = data.get<Transform>(); };
    components[typeid(Transform2D).name()] = [](Component* comp, const json& data) { *static_cast<Transform2D*>(comp) = data.get<Transform2D>(); };
    components[typeid(PhysicBody).name()] = [](Component* comp, const json& data) { *static_cast<PhysicBody*>(comp) = data.get<PhysicBody>(); };
    components[typeid(RotatingBody).name()] = [](Component* comp, const json& data) { *static_cast<RotatingBody*>(comp) = data.get<RotatingBody>(); };
    components[typeid(SphereCollider).name()] = [](Component* comp, const json& data) { *static_cast<SphereCollider*>(comp) = data.get<SphereCollider>(); };
    components[typeid(PlaneCollider).name()] = [](Component* comp, const json& data) { *static_cast<PlaneCollider*>(comp) = data.get<PlaneCollider>(); };
    components[typeid(MeshCollider).name()] = [](Component* comp, const json& data) { *static_cast<MeshCollider*>(comp) = data.get<MeshCollider>(); };
    components[typeid(GravityPoint).name()] = [](Component* comp, const json& data) { *static_cast<GravityPoint*>(comp) = data.get<GravityPoint>(); };
    components[typeid(DelayedDestroy).name()] = [](Component* comp, const json& data) { *static_cast<DelayedDestroy*>(comp) = data.get<DelayedDestroy>(); };
    components[typeid(Health).name()] = [](Component* comp, const json& data) { *static_cast<Health*>(comp) = data.get<Health>(); };
    components[typeid(SingleDamager).name()] = [](Component* comp, const json& data) { *static_cast<SingleDamager*>(comp) = data.get<SingleDamager>(); };
    components[typeid(MultiDamager).name()] = [](Component* comp, const json& data) { *static_cast<MultiDamager*>(comp) = data.get<MultiDamager>(); };
    components[typeid(RayDamager).name()] = [](Component* comp, const json& data) { *static_cast<RayDamager*>(comp) = data.get<RayDamager>(); };
    components[typeid(DamageBlocker).name()] = [](Component* comp, const json& data) { *static_cast<DamageBlocker*>(comp) = data.get<DamageBlocker>(); };
    components[typeid(SoundPlayer).name()] = [](Component* comp, const json& data) { *static_cast<SoundPlayer*>(comp) = data.get<SoundPlayer>(); };
    components[typeid(Star).name()] = [](Component* comp, const json& data) { *static_cast<Star*>(comp) = data.get<Star>(); };
    components[typeid(SpriteCluster).name()] = [](Component* comp, const json& data) { *static_cast<SpriteCluster*>(comp) = data.get<SpriteCluster>(); };
    components[typeid(PointCloud).name()] = [](Component* comp, const json& data) { *static_cast<PointCloud*>(comp) = data.get<PointCloud>(); };
    components[typeid(Constellation).name()] = [](Component* comp, const json& data) { *static_cast<Constellation*>(comp) = data.get<Constellation>(); };
    components[typeid(Beam).name()] = [](Component* comp, const json& data) { *static_cast<Beam*>(comp) = data.get<Beam>(); };
    components[typeid(StarClay).name()] = [](Component* comp, const json& data) { *static_cast<StarClay*>(comp) = data.get<StarClay>(); };
    components[typeid(ParticleEmitter).name()] = [](Component* comp, const json& data) { *static_cast<ParticleEmitter*>(comp) = data.get<ParticleEmitter>(); };
    components[typeid(Nebula).name()] = [](Component* comp, const json& data) { *static_cast<Nebula*>(comp) = data.get<Nebula>(); };
    components[typeid(Mesh).name()] = [](Component* comp, const json& data) { *static_cast<Mesh*>(comp) = data.get<Mesh>(); };
    components[typeid(Rect).name()] = [](Component* comp, const json& data) { *static_cast<Rect*>(comp) = data.get<Rect>(); };
    components[typeid(Button).name()] = [](Component* comp, const json& data) { *static_cast<Button*>(comp) = data.get<Button>(); };
    components[typeid(ImageLabel).name()] = [](Component* comp, const json& data) { *static_cast<ImageLabel*>(comp) = data.get<ImageLabel>(); };
}

//////////////////////////////////////////////////////////////////////////////////

unordered_map<string, function<void(Entity*)>> creator::components;

void creator::Initialize() {
    components[typeid(Transform).name()] = [](Entity* e) { if (!e->HasComponent<Transform>()) e->AddComponent<Transform>(); };
    components[typeid(Transform2D).name()] = [](Entity* e) { if (!e->HasComponent<Transform2D>()) e->AddComponent<Transform2D>(); };
    components[typeid(PhysicBody).name()] = [](Entity* e) { if (!e->HasComponent<PhysicBody>()) e->AddComponent<PhysicBody>(); };
    components[typeid(RotatingBody).name()] = [](Entity* e) { if (!e->HasComponent<RotatingBody>()) e->AddComponent<RotatingBody>(); };
    components[typeid(SphereCollider).name()] = [](Entity* e) { if (!e->HasComponent<SphereCollider>()) e->AddComponent<SphereCollider>(); };
    components[typeid(PlaneCollider).name()] = [](Entity* e) { if (!e->HasComponent<PlaneCollider>()) e->AddComponent<PlaneCollider>(); };
    components[typeid(MeshCollider).name()] = [](Entity* e) { if (!e->HasComponent<MeshCollider>()) e->AddComponent<MeshCollider>(); };
    components[typeid(GravityPoint).name()] = [](Entity* e) { if (!e->HasComponent<GravityPoint>()) e->AddComponent<GravityPoint>(); };
    components[typeid(DelayedDestroy).name()] = [](Entity* e) { if (!e->HasComponent<DelayedDestroy>()) e->AddComponent<DelayedDestroy>(); };
    components[typeid(Health).name()] = [](Entity* e) { if (!e->HasComponent<Health>()) e->AddComponent<Health>(); };
    components[typeid(SingleDamager).name()] = [](Entity* e) { if (!e->HasComponent<SingleDamager>()) e->AddComponent<SingleDamager>(); };
    components[typeid(MultiDamager).name()] = [](Entity* e) { if (!e->HasComponent<MultiDamager>()) e->AddComponent<MultiDamager>(); };
    components[typeid(RayDamager).name()] = [](Entity* e) { if (!e->HasComponent<RayDamager>()) e->AddComponent<RayDamager>(); };
    components[typeid(DamageBlocker).name()] = [](Entity* e) { if (!e->HasComponent<DamageBlocker>()) e->AddComponent<DamageBlocker>(); };
    components[typeid(SoundPlayer).name()] = [](Entity* e) { if (!e->HasComponent<SoundPlayer>()) e->AddComponent<SoundPlayer>(); };
    components[typeid(Star).name()] = [](Entity* e) { if (!e->HasComponent<Star>()) e->AddComponent<Star>(); };
    components[typeid(SpriteCluster).name()] = [](Entity* e) { if (!e->HasComponent<SpriteCluster>()) e->AddComponent<SpriteCluster>(); };
    components[typeid(PointCloud).name()] = [](Entity* e) { if (!e->HasComponent<PointCloud>()) e->AddComponent<PointCloud>(); };
    components[typeid(Constellation).name()] = [](Entity* e) { if (!e->HasComponent<Constellation>()) e->AddComponent<Constellation>(); };
    components[typeid(Beam).name()] = [](Entity* e) { if (!e->HasComponent<Beam>()) e->AddComponent<Beam>(); };
    components[typeid(StarClay).name()] = [](Entity* e) { if (!e->HasComponent<StarClay>()) e->AddComponent<StarClay>(); };
    components[typeid(ParticleEmitter).name()] = [](Entity* e) { if (!e->HasComponent<ParticleEmitter>()) e->AddComponent<ParticleEmitter>(); };
    components[typeid(Nebula).name()] = [](Entity* e) { if (!e->HasComponent<Nebula>()) e->AddComponent<Nebula>(); };
    components[typeid(Mesh).name()] = [](Entity* e) { if (!e->HasComponent<Mesh>()) e->AddComponent<Mesh>(); };
    components[typeid(Rect).name()] = [](Entity* e) { if (!e->HasComponent<Rect>()) e->AddComponent<Rect>(); };
    components[typeid(Button).name()] = [](Entity* e) { if (!e->HasComponent<Button>()) e->AddComponent<Button>(); };
    components[typeid(ImageLabel).name()] = [](Entity* e) { if (!e->HasComponent<ImageLabel>()) e->AddComponent<ImageLabel>(); };
}
