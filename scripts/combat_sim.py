#!/usr/bin/env python
# -*- coding: utf-8 -*-

"""
combat_sim.py
A simple combat simulation script that allows two characters to fight until one is defeated.
""" 

import yaml
import random
import logging, logging.config
import argparse, traceback
from pathlib import Path
from sys import exit
from d7 import dice_expression as d7

from lupa import LuaRuntime

__author__ = "Tim Simpson"
__copyright__ = "Copyright 2025, Tim Simpson"
__credits__ = ["Tim Simpson"]
__license__ = "MIT License"
__version__ = "0.0.1"
__maintainer__ = "Tim Simpson"
__email__ = "tim.programmer@gmail.com"
__status__ = "Prototype"

logger = logging.getLogger(__name__)
handler = logging.StreamHandler()
#formatter = logging.Formatter('%(asctime)s - %(name)s - %(levelname)s - %(message)s')
formatter = logging.Formatter('[%(asctime)s][%(levelname)s] %(message)s')
handler.setFormatter(formatter)
logger.addHandler(handler)
logger.setLevel(logging.DEBUG)
LOG_CONFIG_FILE_NAME = "log_config.ini"

TURN_DURATION = 100         # Duration of a turn in arbitrary ticks, used for cooldowns and timing
CRIT_CAP = 0.45             # Maximum crit chance, can be adjusted for balance
DEF_SCALE = 0.1             # Scaling factor for defense, can be adjusted for balance
RES_SCALE = 0.1             # Scaling factor for resistance, can be adjusted for balance
MAX_INVENTORY_SIZE = 16     # Maximum number of slots in inventory, can be adjusted for balance

ITERATIONS = 1000

def roll_dice(expr: str|int) -> int:
    """Rolls a dice expression and returns the result. Also handles constant values.

    Args:
        expr (str): The dice expression to roll, e.g., '1d6', '2d10+5'.

    Returns:
        int: The result of the dice roll.
    """

    if isinstance(expr, int):
        # If the expression is already an integer, return it directly.
        return expr
    elif 'd' in expr:
        dice = d7.DiceExpression(expr)
        return dice.roll()
    else:
        # If the expression does not contain 'd', treat it as a constant value.
        return int(expr)

class BaseStats:
    def __init__(self, base_stat_block : dict):
        self.health_ = base_stat_block['health']
        self.mana_ = base_stat_block['mana']
        self.stamina_ = base_stat_block['stamina']
        self.strength_ = base_stat_block['strength']
        self.dexterity_ = base_stat_block['dexterity']
        self.intelligence_ = base_stat_block['intelligence']
        self.defense_ = base_stat_block['defense']
        self.resistance_ = base_stat_block['resistance']
        self.luck_ = base_stat_block['luck']
    @property
    def health(self):
        return self.health_
    @property
    def mana(self):
        return self.mana_
    @property
    def stamina(self):
        return self.stamina_
    @property
    def defense(self):
        return self.defense_
    @property
    def resistance(self):
        return self.resistance_
    @property
    def strength(self):
        return self.strength_
    @property
    def dexterity(self):
        return self.dexterity_
    @property
    def intelligence(self):
        return self.intelligence_
    @property
    def luck(self):
        return self.luck_
 
class HealOverTime:
    def __init__(self, hot_data : dict):
        # Amount of healing per pulse
        self.heal_amount_ = hot_data.get('healing', 0)
        # Total duration of the heal over time effect in ticks
        self.duration_ = hot_data.get('duration', 0)
        # Time between each healing pulse
        self.ticks_ = hot_data.get('ticks', 0)

class DamageOverTime:
    def __init__(self, dot_data : dict):
        # Amount of damage per pulse
        self.damage_ = dot_data.get('damage', 0)
        # Total duration of the damage over time effect in ticks
        self.duration_ = dot_data.get('duration', 0)
        # Time between each damage pulse
        self.ticks_ = dot_data.get('ticks', 0)

class StatusEffect:
    def __init__(self, type : str, status_data : dict):
        self.type_ = type  # e.g., 'bleed', 'stun', 'poison', etc.
        self.name_ = status_data.get('name', '')
        self.description_ = status_data.get('description', '')
        # XXX Poision could be instant or DoT need to figure out how to handle that.
        if self.type_ == 'bleed' or self.type_ == 'poison':
            self.dot_ = DamageOverTime(status_data)
        else:
            self.dot_ = None
            # Duration of the status effect in ticks. 
            self.duration_ = status_data.get('duration', 0)
        # Chance of the effect being applied, if applicable.
        # For example, a stun effect might have a chance of 0.1 (10%).
        # If not specified, defaults to 1.0 (100% chance).
        self.chance_ = status_data.get('chance', 1.0)  # Probability of applying the effect

class Item:
    def __init__(self, item_data : dict):
        self.name_ = item_data['name']
        self.type_ = item_data['type']
        self.rarity_ = item_data.get('rarity', 'common')  # e.g., common, uncommon, rare, epic, legendary,  mythic
        # Description of the item, used for tooltips and lore.
        self.description_ = item_data['description']
        # minimum level required to use the item, if not specified, the item is available to all levels.
        self.level_ = item_data.get('level', 1)
        # Attributes that the item provides, e.g., strength, agility, etc.
        self.attributes_ = item_data.get('attributes', {})
        # List of requirements that must be met to use the item.    
        self.requires_ = item_data.get('requires', [])
        # Damage dealt by the item, if applicable
        self.damage_ = item_data.get('damage', 0)
        # Defense provided by the item, if applicable
        self.defense_ = item_data.get('defense', 0)
        # Healing provided by the item, if applicable
        self.healing_ = item_data.get('healing', 0) 
        # Number of times item that can be stacked in inventory and take a single slot.
        # 0 means not stackable.
        # For example, potions or consumables that can be stacked.
        # If not specified, defaults to 0 (not stackable).
        self.stack_ = item_data.get('stack', 0)
        self.stack_size_ = 0
        # Cooldown time in game ticks, 0 means no cooldown. 
        # XXX Need to think about how to handle cooldowns for items.
        # XXX Cooldowns for consumables should probably effect the class of consumable.
        # i.e. Drinking a healing potion should prevent a restoration potion being used as well.
        # Added a 'class' field for this purpose.
        self.cooldown_ = item_data.get('cooldown', 0)
        self.class_ = item_data.get('class', None)  # e.g., 'healing', 'utility'
        self.heal_over_time_ = None
        if 'hot' in item_data:
            # If the item has a heal over time effect, create a HealOverTime object.
            self.heal_over_time_ = HealOverTime(item_data['hot'])
        self.status_effects_ = []
        if 'status' in item_data:
            # If the item has a status effect, create a StatusEffect object.
            for status_name, status_data in item_data['status'].items():
                self.status_effects_.append(StatusEffect(status_name, status_data))
    def __str__(self):
        return f"Item(name={self.name_}, type={self.type_}, rarity={self.rarity_}, description={self.description_}, level={self.level_})"
    def __repr__(self):
        return self.__str__()
    @property
    def name(self):
        return self.name_
    @property
    def damage(self):
        return self.damage_
    @property
    def defense(self):
        return self.defense_
    @property
    def healing(self):
        return self.healing_
    @property
    def stack(self):
        return self.stack_
    @property
    def is_stackable(self):
        return self.stack_ > 0
    @property
    def stack_size(self):
        return self.stack_size_
    @stack_size.setter
    def stack_size(self, value):
        self.stack_size_ = value
 
class Ability:
    def __init__(self, ability_data : dict):
        self.name_ = ability_data['name']
        self.description_ = ability_data['description']
        self.cost_ = ability_data.get('cost', 10)
        self.cost_type_ = ability_data.get('cost_type', 'stamina')  # 'mana' or 'stamina'
        # Cooldown time in turns, 0 means can be used every turn, 1 means every other turn, etc.
        self.cooldown_ = ability_data.get('cooldown', 0)
        self.damage_ = ability_data.get('damage', 0)
        # Multiplier for damage, e.g., 1.5 for 50% more damage
        self.damage_multiplier_ = ability_data.get('damage_multiplier', 1.0)
        self.healing_ = ability_data.get('healing', 0)
        self.effect_ = ability_data.get('effect', None)
        # 'physical', 'fire', 'ice', 'arcane', etc.
        self.type_ = ability_data.get('type', 'physical') 
        self.range_ = ability_data.get('range', 1)  
        # Requirements for the ability to be used, e.g., 'weapon_equipped', 'shield_equipped', etc.
        self.requires_ = ability_data.get('requires', None)
    @property
    def name(self):
        return self.name_
    @property
    def description(self):
        return self.description_
    @property
    def cost(self):
        return self.cost_
    @property
    def cost_type(self):
        return self.cost_type_
    @property
    def cooldown(self):
        return self.cooldown_
    @property
    def damage(self):
        return self.damage_
    @property
    def healing(self):
        return self.healing_
    @property
    def effect(self):
        return self.effect_
    @property
    def type(self):
        return self.type_
    @property
    def range(self):
        return self.range_
    @property
    def damage_multiplier(self):
        return self.damage_multiplier_
    @property
    def requires(self):
        return self.requires_
    def __str__(self):
        return f"Ability(name={self.name_}, description={self.description_}, cost={self.cost_}, type={self.type_})"

class Class:
    def __init__(self, class_data : dict, ability_list : dict):
        self.name_ = class_data['name']
        self.description_ = class_data['description']
        self.base_stats_ = BaseStats(class_data['base_stats'])
        self.abilities_ = {}
        # Load abilities from class data
        for ability_name in class_data.get('abilities', []):
            if ability_name in ability_list:
                self.abilities_[ability_name] = ability_list[ability_name]
            else:
                logger.warning(f"Ability {ability_name} not found in ability list for class {self.name_}.")
        #self.equipment_ = class_data.get('equipment', [])
        self.health_points_ = self.base_stats_.health
        self.mana_points_ = self.base_stats_.mana
        self.stamina_points_ = self.base_stats_.stamina
        self.crit_base_ = class_data.get('crit_base', 'strength')  # Base stat for crit chance calculation
    def __str__(self):
        return f"Class(name={self.name_}, description={self.description_}, base_stats={self.base_stats_})"
    @property
    def name(self):
        return self.name_
    @property
    def description(self):
        return self.description_
    @property
    def base_stats(self):
        return self.base_stats_
    @property
    def abilities(self) -> dict:
        return self.abilities_
    @property
    def health_points(self):
        return self.health_points_
    @property
    def mana_points(self):
        return self.mana_points_
    @property
    def stamina_points(self):
        return self.stamina_points_
    def crit_chance(self) -> float:
        base_crit = 0
        if self.crit_base_ == 'strength': 
            base_crit = self.base_stats_.strength
        elif self.crit_base_ == 'dexterity':
            base_crit = self.base_stats_.dexterity
        elif self.crit_base_ == 'intelligence':
            base_crit = self.base_stats_.intelligence
        else:
            logger.warning(f'Unknown crit base {self.crit_base_} for class {self.name_}.')
        
        # Crit chance is a percentage based on the crit base stat and luck.
        crit_chance = (self.base_stats_.luck + base_crit) * 0.001
        return min(crit_chance, CRIT_CAP)

class Entity:
    def __init__(self, class_info : Class, name : str = None):
        self.class_info_ = class_info
        self.name_ = name if name else 'Unnamed'
        self.health_points_ = class_info.health_points
        self.stamina_points_ = class_info.stamina_points
        self.mana_points_ = class_info.mana_points
        #self.items_ = []
        self.ability_cooldowns_ = { ability: 0 for ability in self.class_info_.abilities.keys() }
        # Items equipped on the entity.
        self.items_equipped_ = {'main_hand': None, 'off_hand': None, 'head': None, 'chest': None, 'legs': None, 'feet': None, 'neck': None, 'ring': None}
        # Items in the entity's inventory.
        self.items_inventory_ = set()
        self.tags_ = set()  # Tags for the entity, e.g., 'weapon_equipped', 'shield_equipped', etc.
    def reset(self):
        # Reset health, mana, stamina and ability cooldowns to initial values.
        self.health_points_ = self.class_info_.health_points
        self.mana_points_ = self.class_info_.mana_points
        self.stamina_points_ = self.class_info_.stamina_points
        self.ability_cooldowns_ = { ability: 0 for ability in self.class_info_.abilities.keys() }
    def __str__(self):
        return f'Entity(name={self.name_}, class={self.class_info_.name})'
    @property
    def name(self):
        return self.name_
    @property
    def health_points(self):
        return self.health_points_
    def damage(self, amount: int):
        if amount < 0:
            logger.warning(f'{self.name_} cannot take negative damage: {amount}.')
            return
        self.health_points_ -= amount
        if self.health_points_ < 0:
            self.health_points_ = 0
    def heal(self, amount: int):
        if amount < 0:
            logger.warning(f'{self.name_} cannot take negative healing: {amount}.')
            return
        self.health_points_ += amount
        if self.health_points_ > self.class_info_.base_stats_.health:
            self.health_points_ = self.class_info_.base_stats_.health
    def select_ability(self, target) -> Ability | None:
        # Select an ability from the classes list that is able to be used.
        # * Needs to not be on cooldown
        # * Needs to be within range
        # * Needs to have enough resource (mana/stamina) to use
        # If there is nothing suitable then return None.
        # XXX leverage Lua for more complex ability selection logic
        # XXX Need to check that requreiments are met, e.g., weapon equipped, etc. 
        for ability_name, ability in self.class_info_.abilities.items():
            if ability.requires and not self.tags_.issuperset(ability.requires):
                continue  # Skip abilities that require tags not present on the entity
            if self.ability_cooldowns_[ability_name] == 0 and range(self, target) <= ability.range:
                if ability.cost_type == 'mana' and self.mana_points_ >= ability.cost:
                    return ability
                elif ability.cost_type == 'stamina' and self.stamina_points_ >= ability.cost:
                    return ability
                elif ability.cost_type == 'health' and self.health_points_ >= ability.cost:
                    return ability
        return None
    def use(self, ability : Ability, target) -> int:
        # Use an ability, applying its effects and updating cooldowns.
        if ability.cost_type == 'mana':
            if self.mana_points_ < ability.cost:
                logger.warning(f'{self.name_} does not have enough mana to use {ability.name_}.')
                return 0
            self.mana_points_ -= ability.cost
        elif ability.cost_type == 'stamina':
            if self.stamina_points_ < ability.cost:
                logger.warning(f'{self.name_} does not have enough stamina to use {ability.name_}.')
                return 0
            self.stamina_points_ -= ability.cost
        elif ability.cost_type == 'health':
            if self.health_points_ < ability.cost:
                logger.warning(f'{self.name_} does not have enough health to use {ability.name_}.')
                return 0
            self.health_points_ -= ability.cost

        # Update cooldowns
        self.ability_cooldowns_[ability.name_] = ability.cooldown_

        dmg, heal = roll_dice(ability.damage), roll_dice(ability.healing)
        # Apply weapon damage if equipped
        if self.items_equipped_['main_hand'] is not None:
            weapon = self.items_equipped_['main_hand']
            dmg += roll_dice(weapon.damage)
            heal += roll_dice(weapon.healing)

        # Apply damage multiplier from ability
        dmg = int(dmg * ability.damage_multiplier)

        # Crit chance calculation, apply before resistances and defenses.
        crit_chance = self.class_info_.crit_chance()
        if random.random() < crit_chance:
            dmg *= 2  # Double damage on crit

        # Need to calculate damage and healing and take into consideration defense, resistances, 
        # crit chance, dodge, parry, block and other effects.
        if ability.type == 'physical':
            dmg -= int(target.class_info_.base_stats_.defense * DEF_SCALE)
        elif ability.type == 'magical':
            dmg -= int(target.class_info_.base_stats_.resistance * RES_SCALE)

        if dmg < 0: dmg = 0  # Ensure damage is not negative
        if heal < 0: heal = 0 # Ensure healing is not negative

        logger.debug(f'{self.name_} uses {ability.name_} on {target.name}. Deals {dmg} damage and heals {heal}.')

        return dmg, heal
    
    def update_cooldowns(self, ticks : int):
        # Update ability cooldowns, decrementing them by 1 if they are greater than 0.
        for name, cooldown in self.ability_cooldowns_.items():
            if cooldown > 0:
                cooldown -= ticks
                if cooldown < 0:
                    cooldown = 0
                self.ability_cooldowns_[name] = cooldown

    def equip(self, item : Item, location : str):
        # Equip an item, applying its effects to the entity.
        if location not in self.items_equipped_:
            logger.error(f"Invalid item location {location} for {self.name_}.")
            exit(1)
        if self.items_equipped_[location] is not None:
            print(f'Replacing {self.items_equipped_[location].name} with {item.name} in {location}.')
        else:
            print(f"{self.name_} equips {item.name} in {location}.")
        self.items_equipped_[location] = item
        # XXX Here you would apply the item's effects, e.g., increase stats, apply status effects, etc.

        # Add appropriate tags based on item type.
        if item.type_ == 'weapon':
            self.tags_ = self.tags_.union({'weapon_equipped'})
        elif item.type_ == 'shield':
            self.tags_ = self.tags_.union({'shield_equipped'})
        elif item.type_ == 'armor':
            self.tags_ = self.tags_.union({'armor_equipped'})
    def add_inventory_item(self, item : Item):
        # Add an item to the entity's inventory.

        # If item is already in inventory and is stackable and the stack is not at maximum size, increase the stack count,
        # before we check for a full inventory.
        if item in self.items_inventory_ and item.is_stackable and item.stack_size < item.stack:
            item.stack_size += 1
            print(f'{self.name_} adds {item.name} to inventory. Current stack size: {item.stack_size}.')
            return

        # Check if inventory is full.
        if len(self.items_inventory_) >= MAX_INVENTORY_SIZE:
            logger.warning(f'{self.name_} cannot add {item.name} to inventory, inventory is full.')
            return
        
        # Add the item to the inventory.
        self.items_inventory_.add(item)
        item.stack_size = 1
        print(f'{self.name_} adds {item.name} to inventory. Current stack size: {item.stack_size}.')

def range(entity_a : Entity, entity_b : Entity) -> int:
    # Placeholder for range calculation logic.
    # In a real game, this would depend on the positions of the entities.
    # For now, we assume they are always within range.
    return 1

class Engine:
    def __init__(self, class_info : dict):
        self.classes_ = class_info
        self.lua_ = LuaRuntime(unpack_returned_tuples=True)
        #self.lua_.execute('print("Lua environment initialized.")')
    def create_character(self, refname : str, class_name : str) -> Entity:
        if class_name in self.classes_:
            return Entity(self.classes_[class_name], refname)
        else:
            logger.error(f"Class {class_name} not found in class data.")
            return None
    def fight(self, entity_list_a : list[Entity], entity_list_b : list[Entity]) -> (int, ):
        turns = 0
        # This is a very simple combat loop, just for demonstration purposes.
        character_a = entity_list_a[0]
        character_b = entity_list_b[0]

        while character_a.health_points > 0 and character_b.health_points > 0:
            # Simulate a turn of combat
            turns += 1

            # XXX determine which character attacks first, maybe based on speed or initiative?
            # Or based on current action in progress.

            # Simulate ability selection and damage calculation
            ability_a = character_a.select_ability(character_b)
            if ability_a is not None:
                damage_a, healing_a = character_a.use(ability_a, character_b)
                character_b.damage(damage_a)
                character_a.heal(healing_a)

            character_a.update_cooldowns(TURN_DURATION)

            if character_b.health_points == 0: 
                break
            
            ability_b = character_b.select_ability(character_a)
            if ability_b is not None:
                damage_b, healing_b = character_b.use(ability_b, character_b)
                character_a.damage(damage_b)
                character_b.heal(healing_b)
            
            character_b.update_cooldowns(TURN_DURATION)

            if character_a.health_points == 0: 
                break

        return (turns, character_a.health_points, character_b.health_points)

def load_data(file_path):
    try:
        with open(file_path, 'r') as file:
            return yaml.safe_load(file)
    except FileNotFoundError:
        print(f'Error: The file {file_path} was not found.')
    except yaml.YAMLError as exc:
        print(f'Error parsing YAML file: {exc}')
    return None


if __name__ == '__main__':
    #root_logger = logging.getLogger()
    #root_logger.setLevel(logging.DEBUG)

    if Path(LOG_CONFIG_FILE_NAME).is_file():
        try:
            logging.config.fileConfig(LOG_CONFIG_FILE_NAME, disable_existing_loggers=False)
        except Exception as e:
            logger.error('Failed to load logging configuration, using default settings.')
            traceback.print_tb(e.__traceback__)
            exit(1)
    else:
        logger.info(f'Log config file {LOG_CONFIG_FILE_NAME} not found. Using default logging configuration.')

    parser = argparse.ArgumentParser(description='Combat Simulation Script')
    parser.add_argument('-i', '--iterations', type=int, default=ITERATIONS, help='Number of combat iterations to simulate')
    parser.add_argument('-V', '--verbose', default = 0, action='count', help='Enable verbose output, use multiple times for more verbosity')
    args = parser.parse_args()

    if args.verbose > 1:
        logger.setLevel(logging.DEBUG)
    elif args.verbose > 0:
        logger.setLevel(logging.INFO)
    else:
        logger.setLevel(logging.WARNING)

    logger.info(f'Combat Simulation started with {args.iterations} iterations.')
    
    print('Combat Simulation Starting...')

    # Load the ability data
    a = load_data('resources/abilities.yml')
    if a is None:
        logger.error('Failed to load ability data. Exiting simulation.')
        exit(1)
    ability_list = { ability['name']: Ability(ability) for ability in a['abilities'] }

    # Load the class data
    c = load_data('resources/classes.yml')
    if c is None:
        logger.error('Failed to load character data. Exiting simulation.')
        exit(1)
    class_list = { cls['name']: Class(cls, ability_list) for cls in c['classes'] }

    item_data = load_data("resources/items.yml")
    if c is None:
        logger.error("Failed to load item data. Exiting simulation.")
        exit(1)
    item_list = { item['name']: Item(item) for item in item_data['items'] }
    #for _, v in item_list.items():
    #    print(f'{v}')

    e = Engine(class_list)

    sa = e.create_character('SimA', 'Duelist')
    sa.equip(item_list['Iron Sword'], 'main_hand')
    sa.add_inventory_item(item_list['Instant Healing Potion I'])
    if sa is None:
        logger.error("Failed to create character SimA. Exiting simulation.")
        exit(1)
    sb = e.create_character('SimB', 'Mage')
    #sb = e.create_character('SimB', 'Duelist')
    #sb.equip(item_list['Iron Sword'], 'main_hand')
    if sb is None:
        logger.error("Failed to create character SimB. Exiting simulation.")
        exit(1)
    #print(f"Starting fight between {','.join([ea.name for ea in entity_list_a])} and {','.join([eb.name for eb in entity_list_b])}")
    turns_min =  1e9
    turns_max = 0
    turns_avg = 0
    character_a_wins = 0
    character_b_wins = 0
    ties = 0
    iteration_count = args.iterations
    # Close calls are when a character wins with less than 20% of their health remaining.
    close = 0
    # Reverso is when the order of combat flips, i.e. SimA wins when it was SimB's turn to attack first.
    # This is to ensure that the combat simulation is fair and not biased towards the first character.
    reverso = 0
    while iteration_count > 0:
        iteration_count -= 1
        sa.reset()
        sb.reset()
        # Flip the order of combat every other iteration
        # This is to simulate different combat scenarios and ensure fairness.
        if iteration_count % 2 == 0:
            (turns, hp_a, hp_b) = e.fight([sa,], [sb,])
        else:
            (turns, hp_b, hp_a) = e.fight([sb,], [sa,])
        turns_avg += turns
        if turns < turns_min:
            turns_min = turns
        if turns > turns_max:
            turns_max = turns
        if hp_a > 0 and hp_b == 0:
            character_a_wins += 1
            if hp_a < sa.class_info_.base_stats_.health * 0.1: close += 1
            if iteration_count % 2 == 1: reverso += 1
        elif hp_b > 0 and hp_a == 0:
            character_b_wins += 1            
            if hp_b < sb.class_info_.base_stats_.health * 0.1: close += 1
            if iteration_count % 2 == 0: reverso += 1
            #print(f"SimB wins with {hp_b} HP remaining.")
        elif hp_a == 0 and hp_b == 0:
            ties += 1
        else:
            logger.error(f"Unexpected fight result: HP A: {hp_a}, HP B: {hp_b}.")
            exit(1)

    turns_avg /= float(args.iterations)

    print(f"Ended after {args.iterations} iterations. Average turns {turns_avg}/{turns_min}/{turns_max}, Win count SimA {character_a_wins}. Win count SimB {character_b_wins}. Ties {ties}. Close calls {close}. Reverses {reverso}.")
    
    print("Combat Simulation Ended.")