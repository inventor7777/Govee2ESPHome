#pragma once
#include <functional>
namespace esphome {
template<typename... Ts> class Action { public: virtual ~Action()=default; virtual void play(const Ts &...)=0; };
template<typename T,typename... Ts> struct TestValue { T value(Ts...) { return {}; } };
}
#define TEMPLATABLE_VALUE(type,name) protected: esphome::TestValue<type,Ts...> name##_; public: void set_##name(type) {}
