////////////////////////////////////////////////////////////////////////////////
// Filename: entityStorage.h
////////////////////////////////////////////////////////////////////////////////
#ifndef _ENTITY_STORAGE_H_
#define _ENTITY_STORAGE_H_

//////////////
// INCLUDES //
//////////////
#include <typeindex>
#include <unordered_map>
#include <vector>
#include "entity.h"
#include "../Lib/timer.h"
#include "../Lib/isingleton.h"

#include <nlohmann/json.hpp>


////////////////////////////////////////////////////////////////////////////////
// Class name: EntityStorage
////////////////////////////////////////////////////////////////////////////////
class EntityStorage : public ISingleton
{
public:
	std::vector<Entity*> entities;
	Entity* gameScene;

private:
	struct ComponentEntityCache
	{
		std::vector<Entity*> entities;
		bool isBuilt = false;
	};

public:
	EntityStorage();
	EntityStorage(const EntityStorage&);
	~EntityStorage();

	Entity* CreateEntity(std::string = "Unnamed", Entity* = nullptr);
	Entity* CloneEntity(Entity* entity);

	Entity* GetEntityByName(std::string);
	std::vector<Entity*> GetAllEntitiesByName(std::string);
	Entity* GetEntityById(int);
	const std::vector<Entity*>& GetEntitiesWithComponent(const std::type_index& componentType);

	template <typename T>
	const std::vector<Entity*>& GetEntitiesWithComponent()
	{
		return GetEntitiesWithComponent(typeid(T));
	}

	void SaveEntityToFile(Entity* entity, const std::string& filename);
	Entity* LoadEntityFromFile(const std::string& filename, Entity* parent = nullptr);

	nlohmann::json SerializeEntity(Entity* entity);
	void DeserializeEntity(Entity* entity, const nlohmann::json& j);

	void Initialize() override;
	void Shutdown();
	void CleanMem();

	void OnEntityComponentAdded(Entity* entity, const std::type_index& componentType);
	void OnEntityComponentRemoved(Entity* entity, const std::type_index& componentType);
	void OnEntityDestroyed(Entity* entity);

private:
	int entityCount = 0;
	std::unordered_map<std::type_index, ComponentEntityCache> componentEntityCaches;
};

#endif
