#include "Core/__internalConfig/LoggerConfig.h"
#include "EntityManager.h"
#include <algorithm>
#include "../Exceptions/IllegalStateException.h"
#include "../Exceptions/ExceptionTrigger.h"
#include "Base/Values/Strings/StringUtils.h"
#include "../Data/Events/ECSEvent.h"

void ska::EntityManager::commonRemoveComponent(const EntityId& entity, ComponentPool& components) {
    const auto removedComponentMask = components.remove(entity);
    m_componentMask[entity][removedComponentMask] = false;

    m_alteredEntities.insert(entity);
}

void ska::EntityManager::refresh() {
	// (What changes meanwhile : the next time)
	const auto altered = std::move(m_alteredEntities);
	m_alteredEntities = {};
	const auto freed = static_cast<std::ptrdiff_t>(m_freedEntities.size());
	for (const auto& entity : altered) {
		auto event = EntityEventType {EntityEventTypeEnum::COMPONENT_ALTER, m_componentMask[entity], entity};
		notifyObservers(event);
	}
	// (Given all the same meanwhile, when there was no other one left : fewer of them)
	const auto told = m_freedEntities.begin() + std::min(freed, static_cast<std::ptrdiff_t>(m_freedEntities.size()));
	m_deletedEntities.insert(m_deletedEntities.end(), m_freedEntities.begin(), told);
	m_freedEntities.erase(m_freedEntities.begin(), told);
}


void ska::EntityManager::commonAddComponent(const EntityId& entity, const unsigned int componentMask) {
    m_componentMask[entity][componentMask] = true;

    m_alteredEntities.insert(entity);
}

ska::EntityId ska::EntityManager::createEntityNoThrow() {
	auto ecsEvent = ECSEvent{ ECSEventType::ENTITIES_ADDED };
	
	EntityId newId{};

	if(!checkEntitiesNumber()) {
		m_entities.erase(std::begin(m_entities));
	}

	// (No other id left : those just freed, all the same)
	if (m_deletedEntities.empty() && m_entities.size() + m_freedEntities.size() >= SKA_ECS_MAX_ENTITIES) {
		std::swap(m_deletedEntities, m_freedEntities);
	}
	if (m_deletedEntities.empty()) {
		// (All the ids given so far : living, or removed and not given again yet)
		newId = EntityId{m_entities.size() + m_freedEntities.size()};
		SLOG(LogLevel::Info) << "Creating new entity id \"" << newId << "\"";
	} else {
		newId = m_deletedEntities[m_deletedEntities.size() - 1];
		SLOG(LogLevel::Info) << "Creating entity id using previously dead entity id \"" << newId << "\"";
		m_deletedEntities.pop_back();		
	}
	m_entities.insert(newId);

	/* Reset all components */
	m_componentMask[newId] &= 0;

	m_alteredEntities.insert(newId);

	ecsEvent.entities.push_back(newId);
	m_ged.ska::Observable<ECSEvent>::notifyObservers(ecsEvent);

	return newId;
}

bool ska::EntityManager::checkEntitiesNumber() const {
	return static_cast<int>(m_entities.size() - m_deletedEntities.size()) < SKA_ECS_MAX_ENTITIES;
}

ska::EntityId ska::EntityManager::createEntity() {
    if (!checkEntitiesNumber()) {
        ExceptionTrigger<ska::IllegalStateException>("Too many entities are currently in use. Unable to create a new one. "
            "Increase SKA_ECS_MAX_ENTITIES at compile time to avoid the problem.");
    }

	return createEntityNoThrow();
}

void ska::EntityManager::setName(const EntityId& entity, const std::string& name) {
	auto ecsEvent = ECSEvent{ ECSEventType::ENTITY_NAMED };
	ecsEvent.entities.push_back(entity);
	ecsEvent.names.push_back(name);
	m_ged.ska::Observable<ECSEvent>::notifyObservers(ecsEvent);
}

void ska::EntityManager::removeEntity(const EntityId& entity) {
	auto ecsEvent = ECSEvent{ ECSEventType::ENTITIES_REMOVED };
	innerRemoveEntity(entity, ecsEvent);
	m_ged.ska::Observable<ECSEvent>::notifyObservers(ecsEvent);
	
	/* Reset all components */
	m_componentMask[entity] &= 0;
}

void ska::EntityManager::innerRemoveEntity(const EntityId& entity, ECSEvent& ecsEvent) {
	if (m_entities.find(entity) == m_entities.end()) {
		const auto startMessage = ("Unable to delete entity #" + StringUtils::intToStr(static_cast<int>(entity)));
		SLOG(LogLevel::Error) << (startMessage + " : this entity doesn't exist or is already deleted");
		return;
	}

	m_entities.erase(entity);
	// Its held components (hold) are gone with it
	for (auto& [type, pool] : m_held) {
		pool->drop(entity);
	}

	m_freedEntities.push_back(entity);

	m_alteredEntities.insert(entity);
	
	ecsEvent.entities.push_back(entity);
}

void ska::EntityManager::removeEntities(const std::unordered_set<EntityId>& exceptions) {
	if (!m_entities.empty()) {
		auto ecsEvent = ECSEvent{ ECSEventType::ENTITIES_REMOVED };
		auto entities = m_entities;
		for (const auto& entity : entities) {
			if (exceptions.find(entity) == exceptions.end()) {
				innerRemoveEntity(entity, ecsEvent);
			}
		}
		m_ged.ska::Observable<ECSEvent>::notifyObservers(ecsEvent);

		for(auto& entity : ecsEvent.entities) {
			/* Reset all components */
			m_componentMask[entity] &= 0;
		}
	}
}

void ska::EntityManager::refreshEntity(const EntityId& entity) {
	auto event = EntityEventType {EntityEventTypeEnum::COMPONENT_ALTER, m_componentMask[entity], entity};
	notifyObservers(event);
}

void ska::EntityManager::refreshEntities() {
	for (const auto& entity : m_entities) {
		auto event = EntityEventType {EntityEventTypeEnum::COMPONENT_ALTER, m_componentMask[entity], entity};
		notifyObservers(event);
	}
}
