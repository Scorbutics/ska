#include <algorithm>
#include <unordered_set>
#include <vector>
#include <doctest.h>
#include "LoggerConfig.h"
#include "Core/ECS/EntityManager.h"

struct ComponentTest1 {
	int t;
};

struct ComponentTest2 {
	char* t;
};

SKA_DEFINE_COMPONENT(ComponentTest1);
SKA_DEFINE_COMPONENT(ComponentTest2);

bool EntityManagerTestIsEntityRemoved(ska::ECSEvent& event, const ska::EntityId& entity) {
	if (event.ecsEventType == ska::ECSEventType::ENTITIES_REMOVED) {
		auto& entitiesRemoved = event.entities;
		auto foundEntity = std::find_if(entitiesRemoved.begin(), entitiesRemoved.end(), [&](const auto& t) {
			return t == entity;
		});
		return foundEntity != entitiesRemoved.end();
	}
	return false;
}

TEST_CASE("[EntityManager]") {
	auto ged = ska::GameEventDispatcher {};
	auto em = ska::EntityManager{ged};
	
	using EntityManagerObserver = ska::Observer<ska::ECSEvent>;
	class EntityManagerObserverTest :
		public EntityManagerObserver {
	public:
		EntityManagerObserverTest() : EntityManagerObserver(std::bind(&EntityManagerObserverTest::onEntityEvent, this, std::placeholders::_1)) {}
	
		std::vector<ska::ECSEvent> events;
	private:
		bool onEntityEvent(const ska::ECSEvent& event) {
			events.push_back(event);
			return true;
		}

	};

	using ComponentObserverParentTest = ska::Observer<const ska::EntityEventType>;

	struct ComponentAlterDataEvent {
		ska::EntityEventTypeEnum event;
		ska::EntityComponentsMask mask;
		ska::EntityId entityId;
	};

	class ComponentObserverTest : 
		public ComponentObserverParentTest {
	public:
		ComponentObserverTest() : 
			ComponentObserverParentTest(std::bind(&ComponentObserverTest::onComponentModified, this, std::placeholders::_1)) {
		}

		bool onComponentModified(const ska::EntityEventType& event) {
			eventType.push_back(ComponentAlterDataEvent { event.value, event.mask, event.id });
			return true;
		}

		std::vector<ComponentAlterDataEvent> eventType;
	};
	
	auto componentObserver = ComponentObserverTest {};
	auto entityObserver = EntityManagerObserverTest{};
	ged.ska::Observable<ska::ECSEvent>::addObserver(entityObserver);
	em.addObserver(componentObserver);

	SUBCASE("AddComponent + GetComponent + refresh") {
		ska::EntityId entity = 0;
		em.addComponent(entity, ComponentTest1{14});
		
		auto component = em.getComponent<ComponentTest1>(entity);

		CHECK(componentObserver.eventType.empty());

		em.refresh();

		CHECK(componentObserver.eventType.size() == 1);
		CHECK(componentObserver.eventType[0].event == ska::EntityEventTypeEnum::COMPONENT_ALTER);
		CHECK(componentObserver.eventType[0].entityId == entity);

		CHECK(component.t == 14);
	}

	SUBCASE("createEntity triggers COMPONENT_ALTER (differents)") {
		ska::EntityId entity1 = em.createEntity();
		ska::EntityId entity2 = em.createEntity();
		
		em.refresh();

		CHECK(componentObserver.eventType.size() == 2);
		const auto entity1Found = std::find_if(componentObserver.eventType.begin(), componentObserver.eventType.end(), [&](const auto& e) {
			return e.entityId == entity1 && e.event == ska::EntityEventTypeEnum::COMPONENT_ALTER;
		}) != componentObserver.eventType.end();
		CHECK(entity1Found);

		const auto entity2Found = std::find_if(componentObserver.eventType.begin(), componentObserver.eventType.end(), [&](const auto& e) {
			return e.entityId == entity2 && e.event == ska::EntityEventTypeEnum::COMPONENT_ALTER;
		}) != componentObserver.eventType.end();

		CHECK(entity2Found);		
		CHECK(entity1 != entity2);
	}

	SUBCASE("getMask (differents)") {
		auto maskNotInitialized = em.getMask<ComponentTest1>();
		auto mask2 = em.getMask<ComponentTest2>();
		CHECK(mask2 != maskNotInitialized);
	}

	SUBCASE("hasComponent") {
		ska::EntityId entity = 0;
		CHECK(!em.hasComponent<ComponentTest1>(entity));
		em.addComponent<ComponentTest1>(entity, ComponentTest1());
		CHECK(em.hasComponent<ComponentTest1>(entity));
	}

	SUBCASE("hasComponent") {
		ska::EntityId entity = 0;
		em.addComponent<ComponentTest1>(entity, ComponentTest1());
		em.removeComponent<ComponentTest1>(entity);
		CHECK(!em.hasComponent<ComponentTest1>(entity));
		em.addComponent<ComponentTest1>(entity, ComponentTest1());
		CHECK(em.hasComponent<ComponentTest1>(entity));
	}

	SUBCASE("removeEntity") {
		CHECK(entityObserver.events.empty());
		ska::EntityId entity = em.createEntity();
		CHECK(entityObserver.events.size() == 1);
		em.addComponent<ComponentTest1>(entity, ComponentTest1());
		
		em.refresh();

		CHECK(componentObserver.eventType.size() == 1);
		CHECK(componentObserver.eventType[0].event == ska::EntityEventTypeEnum::COMPONENT_ALTER);
		CHECK(componentObserver.eventType[0].entityId == entity);

		em.removeEntity(entity);
		CHECK(!em.hasComponent<ComponentTest1>(entity));
		
		em.refresh();

		CHECK(componentObserver.eventType.size() == 2);
		CHECK(componentObserver.eventType[1].event == ska::EntityEventTypeEnum::COMPONENT_ALTER);
		CHECK(componentObserver.eventType[1].entityId == entity);

		CHECK(entityObserver.events.size() == 2);
		CHECK(EntityManagerTestIsEntityRemoved(entityObserver.events[1], entity));

		ska::EntityId entity2 = em.createEntity();
		//Reused deleted entity
		CHECK(entity == entity2);
		CHECK(!em.hasComponent<ComponentTest1>(entity2));
	}

	SUBCASE("removeEntities") {
		auto entity = em.createEntity();
		auto entity2 = em.createEntity();
		auto entity3 = em.createEntity();
		
		CHECK(entityObserver.events.size() == 3);

		em.refresh();
		componentObserver.eventType.clear();

		auto setToNotRemove = std::unordered_set<ska::EntityId>{};
		setToNotRemove.insert(entity2);
		em.removeEntities(setToNotRemove);

		em.refresh();

		CHECK(componentObserver.eventType.size() == 2);
		CHECK(componentObserver.eventType[0].event == ska::EntityEventTypeEnum::COMPONENT_ALTER);
		CHECK(componentObserver.eventType[0].entityId == entity);
		CHECK(componentObserver.eventType[1].event == ska::EntityEventTypeEnum::COMPONENT_ALTER);
		CHECK(componentObserver.eventType[1].entityId == entity3);

		CHECK(entityObserver.events.size() == 4);
		CHECK(EntityManagerTestIsEntityRemoved(entityObserver.events[3], entity));
		
		auto entityX = em.createEntity();

		//Depends of internal storage of std::unordered_set (based on hash) : 
		//we cannot know whether it is entity3 or entity, but we are sure that it's one of those
		CHECK((entityX == entity3 || entityX == entity));
	}

	SUBCASE("Second EntityManager instance : testing the behaviour of component handlers instantiations") {
		ska::EntityId entity = 0;
		auto em2 = ska::EntityManager{ged};
		em2.addComponent<ComponentTest1>(entity, ComponentTest1());
		em2.addComponent<ComponentTest2>(entity, ComponentTest2());
	}
}
struct ComponentTestShared1 {
	int value = 0;
};
struct ComponentTestShared2 {
	int value = 0;
};
SKA_DEFINE_COMPONENT(ComponentTestShared1);
SKA_DEFINE_COMPONENT(ComponentTestShared2);

TEST_CASE("[EntityManager] the component type ids are global : each entity manager has the storages of the types it uses") {
	auto ged = ska::GameEventDispatcher {};
	{
		auto first = ska::EntityManager{ ged };
		const auto entity = first.createEntity();
		first.addComponent<ComponentTestShared1>(entity, ComponentTestShared1{ 1 });
		first.addComponent<ComponentTestShared2>(entity, ComponentTestShared2{ 2 });
	}
	// Another entity manager uses the types in another order : the storage of the first type is created after the second one
	auto second = ska::EntityManager{ ged };
	const auto entity = second.createEntity();
	second.addComponent<ComponentTestShared2>(entity, ComponentTestShared2{ 20 });
	second.addComponent<ComponentTestShared1>(entity, ComponentTestShared1{ 10 });
	CHECK(second.getComponent<ComponentTestShared1>(entity).value == 10);
	CHECK(second.getComponent<ComponentTestShared2>(entity).value == 20);
}

TEST_CASE("[EntityManager] A component held by several owners") {
	auto ged = ska::GameEventDispatcher{};
	auto em = ska::EntityManager{ ged };
	const auto entity = em.createEntity();
	em.addComponent<ComponentTest1>(entity, ComponentTest1{ 42 });

	SUBCASE("Held : taken away, kept aside, back as it was when released") {
		em.hold<ComponentTest1>(entity);
		CHECK(!em.hasComponent<ComponentTest1>(entity));
		CHECK(em.held<ComponentTest1>(entity));
		REQUIRE(em.find<ComponentTest1>(entity) != nullptr);
		CHECK(em.find<ComponentTest1>(entity)->t == 42);
		em.release<ComponentTest1>(entity);
		CHECK(em.hasComponent<ComponentTest1>(entity));
		CHECK(!em.held<ComponentTest1>(entity));
		CHECK(em.getComponent<ComponentTest1>(entity).t == 42);
	}

	SUBCASE("Two owners : back at the last release only") {
		em.hold<ComponentTest1>(entity);
		em.hold<ComponentTest1>(entity);
		em.release<ComponentTest1>(entity);
		CHECK(!em.hasComponent<ComponentTest1>(entity));
		em.release<ComponentTest1>(entity);
		CHECK(em.hasComponent<ComponentTest1>(entity));
		CHECK(em.getComponent<ComponentTest1>(entity).t == 42);
	}

	SUBCASE("Released too many times : nothing") {
		em.release<ComponentTest1>(entity);
		CHECK(em.hasComponent<ComponentTest1>(entity));
	}

	SUBCASE("Without the component : nothing to put back") {
		const auto other = em.createEntity();
		em.hold<ComponentTest1>(other);
		CHECK(em.held<ComponentTest1>(other));
		CHECK(em.find<ComponentTest1>(other) == nullptr);
		em.release<ComponentTest1>(other);
		CHECK(!em.hasComponent<ComponentTest1>(other));
	}

	SUBCASE("Added again while held : that one is kept") {
		em.hold<ComponentTest1>(entity);
		em.addComponent<ComponentTest1>(entity, ComponentTest1{ 7 });
		em.release<ComponentTest1>(entity);
		CHECK(em.getComponent<ComponentTest1>(entity).t == 7);
	}

	SUBCASE("The entity removed : its held components are dropped") {
		em.hold<ComponentTest1>(entity);
		em.removeEntity(entity);
		CHECK(!em.held<ComponentTest1>(entity));
	}
}

TEST_CASE("[EntityManager] An id freed is given again only once the systems are told") {
	auto ged = ska::GameEventDispatcher{};
	auto em = ska::EntityManager{ ged };
	const auto a = em.createEntity();
	const auto b = em.createEntity();
	em.refresh();

	SUBCASE("Before the refresh : another id ; after it : that one") {
		em.removeEntity(a);
		const auto c = em.createEntity();
		CHECK(c != a);
		CHECK(c != b);
		em.refresh();
		CHECK(em.createEntity() == a);
	}

	SUBCASE("Many of them : never one that lives") {
		auto living = std::unordered_set<ska::EntityId>{ a, b };
		for (auto round = 0; round < 200; round++) {
			const auto gone = *living.begin();
			em.removeEntity(gone);
			living.erase(gone);
			for (auto k = 0; k < 1 + round % 3; k++) {
				const auto made = em.createEntity();
				CHECK(living.insert(made).second);
				CHECK(made != gone);
			}
			if (round % 4 == 0) {
				em.refresh();
			}
		}
	}

	SUBCASE("All the ids given : those just freed, all the same") {
		auto last = std::vector<ska::EntityId>{};
		for (auto k = 2; k < ska::SKA_ECS_MAX_ENTITIES; k++) {
			last.push_back(em.createEntity());
		}
		em.removeEntity(last.back());
		CHECK(em.createEntity() == last.back());
	}

	SUBCASE("Made while the systems are told : never one that lives, nor one set aside") {
		struct Maker : public ska::Observer<const ska::EntityEventType> {
			explicit Maker(ska::EntityManager& entities) : ska::Observer<const ska::EntityEventType>([this](const ska::EntityEventType&) {
				if (!done) {
					done = true;
					made = em.createEntity();
				}
				return true;
			}), em(entities) {}
			ska::EntityManager& em;
			bool done = false;
			ska::EntityId made{};
		};
		auto maker = Maker{ em };
		em.addObserver(maker);
		em.removeEntity(a);
		em.refresh();
		CHECK(maker.done);
		CHECK(maker.made != a);
		CHECK(maker.made != b);
		em.removeObserver(maker);
		CHECK(em.createEntity() == a);
	}
}
