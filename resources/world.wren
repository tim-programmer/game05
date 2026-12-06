class World {
    foreign static definePrefab_(name, definition)

    static prefab(name, definition) {
        definePrefab_(name, pack_(definition, 0))
    }

    static pack_(value, depth) {
        if (depth > 32) Fiber.abort("Prefab definition is nested too deeply.")
        if (value is Map) {
            return [true, value.keys.map {|key| [key, pack_(value[key], depth + 1)] }.toList]
        }
        if (value is List) {
            return [false, value.map {|entry| pack_(entry, depth + 1) }.toList]
        }
        return value
    }
}
