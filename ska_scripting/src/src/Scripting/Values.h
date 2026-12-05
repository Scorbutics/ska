#pragma once
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
#include "Runtime/Value/NodeValue.h"

namespace ska {
	namespace scripting {
		/* The values of the scripts and those of C++ */

		inline int ToInt(const NodeValue& value) { return static_cast<int>(value.nodeval<ska::Integer>()); }
		inline const std::string& ToString(const NodeValue& value) { return *value.nodeval<StringShared>(); }

		// A value given to a script : an int (any integer), a bool, a float, a string, a list of those
		inline NodeValue Value(NodeValue value) { return value; }
		inline NodeValue Value(bool value) { return NodeValue{ value }; }
		inline NodeValue Value(double value) { return NodeValue{ value }; }
		inline NodeValue Value(std::string value) { return NodeValue{ std::make_shared<std::string>(std::move(value)) }; }
		inline NodeValue Value(const char* value) { return Value(std::string{ value }); }
		template <class T, std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool>, int> = 0>
		NodeValue Value(T value) { return NodeValue{ static_cast<ska::Integer>(value) }; }

		// A list, each item as "item" gives it
		template <class Container, class Item>
		NodeValue List(const Container& values, Item&& item) {
			auto list = std::make_shared<NodeValueArrayRaw>();
			for (const auto& value : values) {
				list->push_back(Value(item(value)));
			}
			return NodeValue{ NodeValueArray{ std::move(list) } };
		}
		template <class Container>
		NodeValue List(const Container& values) {
			return List(values, [](const auto& value) { return static_cast<std::decay_t<decltype(value)>>(value); });
		}

		/* Native functions with their arguments typed */

		namespace detail {
			// An argument of a script as C++ takes it
			template <class T> struct Argument;
			template <> struct Argument<int> { static int read(const NodeValue& value) { return ToInt(value); } };
			template <> struct Argument<ska::Integer> { static ska::Integer read(const NodeValue& value) { return value.nodeval<ska::Integer>(); } };
			template <> struct Argument<bool> { static bool read(const NodeValue& value) { return value.nodeval<bool>(); } };
			template <> struct Argument<double> { static double read(const NodeValue& value) { return value.nodeval<double>(); } };
			template <> struct Argument<std::string> { static const std::string& read(const NodeValue& value) { return ToString(value); } };
			// As it is (an entity handle, a function, a list)
			template <> struct Argument<NodeValue> { static const NodeValue& read(const NodeValue& value) { return value; } };

			template <class F> struct Signature : Signature<decltype(&F::operator())> {};
			template <class C, class R, class... A> struct Signature<R(C::*)(A...) const> { using Result = R; using Arguments = std::tuple<std::decay_t<A>...>; };
			template <class C, class R, class... A> struct Signature<R(C::*)(A...)> { using Result = R; using Arguments = std::tuple<std::decay_t<A>...>; };

			template <class F, std::size_t... I>
			NodeValue Invoke(F& function, const std::vector<NodeValue>& arguments, std::index_sequence<I...>) {
				using Arguments = typename Signature<F>::Arguments;
				if constexpr (std::is_void_v<typename Signature<F>::Result>) {
					function(Argument<std::tuple_element_t<I, Arguments>>::read(arguments[I])...);
					return NodeValue{};
				} else {
					return Value(function(Argument<std::tuple_element_t<I, Arguments>>::read(arguments[I])...));
				}
			}
		}

		// Binds a function of a script template to a lambda whose parameters are those of the template : int, bool, double,
		// const std::string&, or const NodeValue& (as it comes). It returns nothing, a NodeValue, or a value (Value).
		//   Bind(builder, "heal", [](int index, int amount) { ... });
		template <class Builder, class F>
		void Bind(Builder& builder, std::string name, F function) {
			constexpr auto Count = std::tuple_size_v<typename detail::Signature<F>::Arguments>;
			builder.bindField(name, [function = std::move(function), name](std::vector<NodeValue> arguments) mutable -> NodeValue {
				if (arguments.size() < Count) {
					throw std::runtime_error(name + " : " + std::to_string(Count) + " arguments expected, " + std::to_string(arguments.size()) + " given");
				}
				return detail::Invoke(function, arguments, std::make_index_sequence<Count>{});
			});
		}
	}
}
