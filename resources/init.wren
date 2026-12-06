import "world" for World

class GoblinWarrior {
    static definition {
        return {
            "tags": {
                "friendly": ["Orc", "Goblin", "Troll"],
                "melee": {"damage": "1d4+2"},
                "harmable": "1d4+8",
                "stamina": "1d4+4",
                "mana": "1d4+5",
                "lootable": {"type": "copper", "quantity": "1d4", "experience": "1d8+10"},
                "inventory": [{"item": "Rusty Axe", "equipped": true}],
                "stats": {
                    "level": 1,
                    "strength": 8,
                    "dexterity": 6,
                    "intelligence": 4,
                    "wisdom": 3,
                    "constitution": 12,
                    "charisma": 2,
                    "movement_speed": 1,
                    "race": "Goblin"
                },
                "perceptive": {"sight_range": 3, "hearing_range": 3, "max_sight_radius": 5}
            }
        }
    }
}

class Game {
    static init(world) {
        world.prefab("Goblin Warrior", GoblinWarrior.definition)
    }
}
