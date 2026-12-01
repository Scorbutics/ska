#include "__internalConfig/LoggerConfig.h"
#include "EngineModule.h"
#include "ScriptVM.h"
#include "Core/ECS/EntityLocator.h"
#include "Core/Data/MemoryScript.h"
#include "Core/ECS/Basics/Input/InputComponent.h"
#include "Core/ECS/Basics/Physic/PositionComponent.h"
#include <sstream>
#include "Base/Values/Numbers/NumberUtils.h"

namespace ska {
	namespace scripting {
		struct EngineModuleLog;
	}
}
SKA_LOGC_CONFIG(ska::LogLevel::Info, ska::scripting::EngineModuleLog);
#define LOG_INFO SLOG_STATIC(ska::LogLevel::Info, ska::scripting::EngineModuleLog)

namespace {
	const std::string& StringParameter(const ska::NodeValue& value) {
		return *value.nodeval<ska::StringShared>();
	}
}

ska::scripting::EngineModule::EngineModule(ScriptVM& vm, EntityManager& entityManager, const EntityLocator& locator, const EntityHandles& handles, MemoryScript* savegame) :
	lang::Module<bytecode::Interpreter> { vm.modules(), "ska.engine", "std:ska.engine" },
	m_vm(vm),
	m_entityManager(entityManager),
	m_handles(handles),
	m_random(NumberUtils::newSeed()),
	m_builder(BridgeBuilder<bytecode::Interpreter> { m_bridge }) {

	registerComponent<InputComponent>("InputComponent");
	// The code sent to the development console sees the engine functions
	vm.addConsolePrelude("Engine = import \"bind:ska.engine\"");

	m_builder.bindField("wait", [this](std::vector<NodeValue> params) {
		const auto duration = params[0].nodeval<ska::Integer>();
		m_vm.wait(duration > 0 ? static_cast<unsigned int>(duration) : 0u);
		return NodeValue{};
	});

	m_builder.bindField("log", [this](std::vector<NodeValue> params) {
		LOG_INFO << "[" << m_vm.context().name << "] " << StringParameter(params[0]);
		return NodeValue{};
	});

	m_builder.bindField("random", [this](std::vector<NodeValue> params) {
		const auto max = params[0].nodeval<ska::Integer>();
		if (max <= 0) {
			return NodeValue{ ska::Integer{ 0 } };
		}
		return NodeValue{ std::uniform_int_distribution<ska::Integer>{ 0, max - 1 }(m_random) };
	});

	m_builder.bindField("origin", [this](std::vector<NodeValue>) {
		return NodeValue{ m_handles.handle(m_vm.context().origin) };
	});

	m_builder.bindField("entity", [this, &locator](std::vector<NodeValue> params) {
		const auto* entity = locator.getEntityId(StringParameter(params[0]));
		return NodeValue{ entity == nullptr ? -ska::Integer{ 1 } : m_handles.handle(*entity) };
	});

	m_builder.bindField("describe", [this, &locator](std::vector<NodeValue> params) {
		const auto entity = m_handles.entity(params[0].nodeval<ska::Integer>());
		auto text = std::stringstream{};
		const auto name = locator.getName(entity);
		text << "#" << params[0].nodeval<ska::Integer>();
		if (!name.empty()) {
			text << " \"" << name << "\"";
		}
		if (m_entityManager.hasComponent<PositionComponent>(entity)) {
			const auto& position = m_entityManager.getComponent<PositionComponent>(entity);
			text << " at (" << static_cast<int>(position.x) << "," << static_cast<int>(position.y) << ")";
		}
		text << " components:";
		for (const auto& component : m_entityManager.componentNames(entity)) {
			text << " " << (component.compare(0, 5, "ska::") == 0 ? component.substr(5) : component);
		}
		return NodeValue{ std::make_shared<std::string>(text.str()) };
	});

	m_builder.bindField("variables", [savegame](std::vector<NodeValue>) {
		auto names = std::make_shared<NodeValueArrayRaw>();
		if (savegame != nullptr) {
			for (const auto& [name, value] : savegame->getGameVariables()) {
				names->push_back(NodeValue{ std::make_shared<std::string>(name + "=" + std::to_string(value)) });
			}
		}
		return NodeValue{ std::move(names) };
	});

	m_builder.bindField("exists", [this](std::vector<NodeValue> params) {
		return NodeValue{ m_handles.find(params[0].nodeval<ska::Integer>()).has_value() };
	});

	m_builder.bindField("on", [this](std::vector<NodeValue> params) {
		return NodeValue{ static_cast<ska::Integer>(m_vm.addHook(StringParameter(params[0]), params[1])) };
	});

	m_builder.bindField("removeHook", [this](std::vector<NodeValue> params) {
		const auto hook = params[0].nodeval<ska::Integer>();
		if (hook > 0) {
			m_vm.removeHook(static_cast<std::size_t>(hook));
		}
		return NodeValue{};
	});

	m_builder.bindField("disableComponent", [this](std::vector<NodeValue> params) {
		component(StringParameter(params[1])).disable(m_handles.entity(params[0].nodeval<ska::Integer>()));
		return NodeValue{};
	});

	m_builder.bindField("enableComponent", [this](std::vector<NodeValue> params) {
		component(StringParameter(params[1])).enable(m_handles.entity(params[0].nodeval<ska::Integer>()));
		return NodeValue{};
	});

	m_builder.bindField("variable", [savegame](std::vector<NodeValue> params) {
		return NodeValue{ savegame == nullptr ? ska::Integer{ 0 } : static_cast<ska::Integer>(savegame->getGameVariable(StringParameter(params[0]))) };
	});

	m_builder.bindField("setVariable", [savegame](std::vector<NodeValue> params) {
		if (savegame != nullptr) {
			savegame->setGameVariable(StringParameter(params[0]), static_cast<int>(params[1].nodeval<ska::Integer>()));
		}
		return NodeValue{};
	});

	m_builder.bindField("script", [this](std::vector<NodeValue> params) {
		auto arguments = std::vector<std::string>{};
		const auto& values = params[1].nodeval<NodeValueArray>();
		if (values != nullptr) {
			for (const auto& value : *values) {
				arguments.push_back(value.convertString());
			}
		}
		auto context = ScriptContext{};
		context.origin = m_vm.context().origin;
		m_vm.start(StringParameter(params[0]), std::move(arguments), std::move(context));
		return NodeValue{};
	});

	m_builder.generate();
}

std::size_t ska::scripting::EngineModule::emit(const std::string& event, const std::optional<EntityId>& entity) {
	auto context = ScriptContext{};
	context.origin = entity;
	return m_vm.emit(event, { NodeValue{ m_handles.handle(entity) } }, std::move(context));
}

const ska::scripting::EngineModule::ComponentAccess& ska::scripting::EngineModule::component(const std::string& name) const {
	auto access = m_components.find(name);
	if (access == m_components.end()) {
		throw std::runtime_error("the component \"" + name + "\" cannot be disabled by the scripts (not registered)");
	}
	return access->second;
}
