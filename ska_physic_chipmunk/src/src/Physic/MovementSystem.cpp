#include "Physic/__internalConfig/LoggerConfig.h"
#include "MovementSystem.h"
#include "Space.h"
#include "Core/ECS/Basics/Physic/MovementComponent.h"
#include <cmath>

ska::cp::MovementSystem::MovementSystem(ska::EntityManager& em, Space& space) :
	System(em),
	m_space(space) {
}

void ska::cp::MovementSystem::adjustVelocity(const ska::EntityId& entityId, ska::cp::Body& body, const ska::ForceComponent& fc) {
	auto bodyVelocity = ska::Point<float>{ fc.x * 10 , fc.y * 10 };
	body.setVelocity(std::move(bodyVelocity));
}

void ska::cp::MovementSystem::refresh(unsigned int ellapsedTime) {
	const auto& entities = getEntities();
	for (const auto& entity : entities) {
		auto& fc = m_componentAccessor.get<ska::ForceComponent>(entity);
		const auto& bc = m_componentAccessor.get<ska::cp::HitboxComponent>(entity);
		auto& pc = m_componentAccessor.get<ska::PositionComponent>(entity);
		auto& mc = m_componentAccessor.get<ska::MovementComponent>(entity);

		auto& controlBody = m_space.getBody(bc.controlBodyIndex);

		//Velocity : control body
		if (bc.controlBodyIndex != bc.bodyIndex) {
			adjustVelocity(entity, controlBody, fc);
		}

		mc.vx = static_cast<float>(controlBody.getVelocity().x) / 50;
		mc.vy = static_cast<float>(controlBody.getVelocity().y) / 50;
		fc.y = fc.x = 0;
		
		auto& body = m_space.getBody(bc.bodyIndex);

		//Position : body
		const auto position = body.getPosition();
		// A position lost by the solver (not a number : ex a constraint between two bodies of infinite mass) : the body
		// goes back to the last position of the entity, still. Else the entity would be at a position of nothing for
		// good (a number that is not one truncated : 0 on the web), the camera following it (the world drawn black)
		if (!std::isfinite(position.x) || !std::isfinite(position.y)) {
			SLOG(ska::LogLevel::Error) << "Physics : the body of the entity " << entity << " lost its position (not a number), back to " << pc.x << "; " << pc.y;
			const auto back = ska::cp::Vect{ static_cast<float>(pc.x), static_cast<float>(pc.y) };
			body.setPosition(back);
			body.setVelocity(ska::cp::Vect{ 0.F, 0.F });
			controlBody.setPosition(back);
			controlBody.setVelocity(ska::cp::Vect{ 0.F, 0.F });
			continue;
		}
		const auto& shape = m_space.getShape(bc.shapeIndex);
		const auto& entityDimensions = shape.getDimensions();
		pc.x = static_cast<long>(position.x);
		pc.y = static_cast<long>(position.y);

		//Rotation : body
		const auto rotation = body.getRotation();
		pc.rotationX = static_cast<float>(rotation.x);
		pc.rotationY = static_cast<float>(rotation.y);

		//Update control body to keep it always near the real body
		controlBody.setPosition(position);
	}
}
