import "world" for World

foreign class harmable {
    cur_hp{ 0 }
    max_hp{ 0 }
}

class Game {
    static init(world) {
        System.print("Game initialized")
    }

    static onUpdate() {
        System.print("Game updated")
    }
}