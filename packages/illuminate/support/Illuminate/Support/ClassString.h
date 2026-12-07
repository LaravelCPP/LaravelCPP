#pragma once
#include <string>
#include <typeinfo>

namespace Illuminate::Support {

template <class T>
inline std::string classString() {
    return typeid(T).name();
}

}
