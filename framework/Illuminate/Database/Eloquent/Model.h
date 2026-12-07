#pragma once
#include <string>
#include <vector>

#include "Illuminate/Database/Connection.h"
#include "Illuminate/Support/Value.h"
#include "Illuminate/Support/helpers.h"

namespace Illuminate::Database::Eloquent {

template <class Derived>
class Model {
public:
    static QueryBuilder query() { return Illuminate::db().query(Derived::tableName()); }
    static Value all() { return query().get(); }
    static Value find(const Value& id) { return query().find(id); }
    static Value firstWhere(const std::string& column, const Value& value) { return query().where(column, value).first(); }
    static Value create(Value attributes) { return query().create(std::move(attributes)); }
    static long long count() { return query().count(); }
    static Value updateById(const Value& id, Value attributes) {
        query().updateById(id, attributes);
        return find(id);
    }
    static bool destroy(const Value& id) { return query().deleteById(id); }

    static Value findOrFail(const Value& id) {
        Value record = find(id);
        if (record.isNull()) throw std::runtime_error("Model not found.");
        return record;
    }

    const Value& attributes() const { return attributes_; }
    Value getAttribute(const std::string& key) const { return attributes_.isObject() && attributes_.has(key) ? attributes_[key] : Value(); }
    void setAttribute(const std::string& key, Value value) { attributes_[key] = std::move(value); }

    Value toArray() const {
        Value out = attributes_;
        for (const auto& hidden : Derived::hidden()) out.remove(hidden);
        return out;
    }

protected:
    Value attributes_ = Value::object();
};

}
