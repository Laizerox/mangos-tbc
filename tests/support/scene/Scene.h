/*
 * This file is part of the CMaNGOS Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#ifndef TEST_SUPPORT_SCENE_SCENE_H
#define TEST_SUPPORT_SCENE_SCENE_H

#include "RecordingAI.h"
#include "TestCreature.h"
#include "support/world/ScopedConfig.h"

#include <deque>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace MaNGOS::Test
{
    class Scene;

    // The two hostile sides on the combat map.
    enum class Side
    {
        Monster,
        Raid,
    };

    struct Seed
    {
            uint32 value;
    };

    // Tick lengths for a run: fixed, or drawn from the scene's seeded generator.
    struct Ticks
    {
            Ticks(Milliseconds fixed) : min(fixed), max(fixed) {}
            Ticks(Milliseconds shortest, Milliseconds longest) : min(shortest), max(longest) {}
            Milliseconds min;
            Milliseconds max;
    };

    // Describes one creature and puts it on the map with Spawn(). Every setter is optional. With
    // none: level 60, 10000 health, normal rank, humanoid, monster side, at (100, 100), standing
    // still with melee off, the plain core CreatureAI.
    class CreatureBuilder
    {
        public:
            CreatureBuilder(Scene& scene, std::string name) : m_scene(scene), m_name(std::move(name)) {}

            CreatureBuilder& SetEntry(uint32 entry)
            {
                m_entry = entry;
                return *this;
            }
            CreatureBuilder& SetLevel(uint32 level)
            {
                m_level = level;
                return *this;
            }
            CreatureBuilder& SetHealth(uint32 health)
            {
                m_health = health;
                return *this;
            }
            CreatureBuilder& SetElite(CreatureEliteType rank)
            {
                m_rank = rank;
                return *this;
            }
            CreatureBuilder& SetType(CreatureType type)
            {
                m_type = type;
                return *this;
            }
            CreatureBuilder& SetSide(MaNGOS::Test::Side side)
            {
                m_side = side;
                return *this;
            }
            CreatureBuilder& SetPosition(float x, float y)
            {
                m_x = x;
                m_y = y;
                return *this;
            }
            // Stands `yards` east of `other`.
            CreatureBuilder& SetPositionNear(Unit const& other, float yards)
            {
                return SetPosition(other.GetPositionX() + yards, other.GetPositionY());
            }
            // Swings at its victim every `attackTime` for a fixed amount, and chases it.
            CreatureBuilder& SetMelee(float damage, Milliseconds attackTime)
            {
                m_meleeDamage = damage;
                m_attackTime = attackTime;
                return *this;
            }
            // Runs AI `T`, made as T(creature, args...).
            template<typename T, typename... Args>
            CreatureBuilder& SetAI(Args... args)
            {
                m_makeAI = [args...](TestCreature& c) -> std::unique_ptr<UnitAI>
                {
                    return std::make_unique<T>(&c, args...);
                };
                return *this;
            }
            // Runs the plain core AI and writes what hits it to the scene's timeline.
            CreatureBuilder& SetRecordingAI();

            TestCreature& Spawn();

        private:
            Scene& m_scene;
            std::string m_name;
            uint32 m_entry = 0;
            uint32 m_level = 60;
            uint32 m_health = 10'000;
            CreatureEliteType m_rank = CREATURE_ELITE_NORMAL;
            CreatureType m_type = CREATURE_TYPE_HUMANOID;
            MaNGOS::Test::Side m_side = Side::Monster;
            float m_x = 100.0f;
            float m_y = 100.0f;
            float m_meleeDamage = 0.0f;
            Milliseconds m_attackTime = 0ms;
            std::function<std::unique_ptr<UnitAI>(TestCreature&)> m_makeAI;
    };

    // One test's world on the shared combat map: the creatures, the spell rows, config overrides,
    // the clock and the seed. Owns all of it and undoes all of it when it goes.
    class Scene
    {
        public:
            explicit Scene(Seed seed = {7}) : m_seed(seed.value), m_tickLengths(seed.value) {}
            ~Scene()
            {
                while (!m_creatures.empty())
                    m_creatures.pop_back();
                while (!m_guards.empty())
                    m_guards.pop_back();
            }
            Scene(Scene const&) = delete;
            Scene& operator=(Scene const&) = delete;

            CreatureBuilder Creature(std::string name = "Creature") { return CreatureBuilder(*this, std::move(name)); }

            // A spell_template row, found by sSpellTemplate from the next Cast, Tick or run.
            SpellRow& AddSpell(uint32 id) { return m_spells.Add(id); }

            template<typename Key, typename Value>
            void SetConfig(Key key, Value value)
            {
                m_guards.push_back(std::make_shared<ScopedConfig<Key, decltype(sWorld.getConfig(key))>>(key, value));
            }

            SpellCastResult Cast(Unit& caster, uint32 spellId, Unit& target)
            {
                m_spells.Publish();
                return caster.CastSpell(&target, spellId, TRIGGERED_NONE);
            }

            // One world update: Map::Update and everything under it, then each OnTick step.
            void Tick(Milliseconds diff)
            {
                m_spells.Publish();
                m_clock.Advance(diff);
                m_map.GetMap().Update(uint32(diff.count()));
                for (auto& step : m_steps)
                    step(diff);
            }
            void RunFor(Milliseconds total, Ticks ticks = Ticks(100ms))
            {
                Milliseconds const end = GetElapsed() + total;
                while (GetElapsed() < end)
                    Tick(std::min(NextTick(ticks), end - GetElapsed()));
            }
            // Ticks until `done` returns true. False when `timeout` passes first.
            bool RunUntil(std::function<bool()> const& done, Milliseconds timeout, Ticks ticks = Ticks(100ms))
            {
                Milliseconds const end = GetElapsed() + timeout;
                while (!done())
                {
                    if (GetElapsed() >= end)
                        return false;
                    Tick(NextTick(ticks));
                }
                return true;
            }

            Milliseconds GetElapsed() const { return m_clock.GetElapsed(); }
            void OnTick(std::function<void(Milliseconds diff)> step) { m_steps.push_back(std::move(step)); }
            MaNGOS::Test::Timeline& GetTimeline() { return m_timeline; }
            Map& GetMap() { return m_map.GetMap(); }

        private:
            friend class CreatureBuilder;

            // Spell rows for this scene. Rows are taken out of sSpellTemplate only when this goes,
            // after the creatures, because auras keep a pointer to their row.
            class SpellRows
            {
                public:
                    ~SpellRows()
                    {
                        for (auto& row : m_rows)
                            CombatMap::Get().SetSpell(row->GetId(), nullptr);
                    }
                    SpellRow& Add(uint32 id) { return *m_rows.emplace_back(std::make_unique<SpellRow>(id)); }
                    void Publish()
                    {
                        if (m_published == m_rows.size())
                            return;
                        for (auto& row : m_rows)
                            CombatMap::Get().SetSpell(row->GetId(), &row->GetEntry());
                        SpellTargetMgr::Initialize();
                        m_published = m_rows.size();
                    }

                private:
                    std::vector<std::unique_ptr<SpellRow>> m_rows;
                    size_t m_published = 0;
            };

            Milliseconds NextTick(Ticks const& ticks)
            {
                std::uniform_int_distribution<int64> length(ticks.min.count(), ticks.max.count());
                return Milliseconds(length(m_tickLengths));
            }

            // Destroyed in reverse: creatures, their templates and names, the timeline, spell rows,
            // config overrides, the seed, the clock.
            CombatMap& m_map = CombatMap::Get();
            SimClock m_clock;
            ScopedRandomSeed m_seed;
            std::mt19937 m_tickLengths;
            std::vector<std::shared_ptr<void>> m_guards;
            SpellRows m_spells;
            MaNGOS::Test::Timeline m_timeline;
            std::vector<std::function<void(Milliseconds)>> m_steps;
            std::deque<std::string> m_names;
            std::deque<CreatureInfo> m_infos;
            std::vector<std::unique_ptr<TestCreature>> m_creatures;
    };

    inline CreatureBuilder& CreatureBuilder::SetRecordingAI()
    {
        Scene& scene = m_scene;
        m_makeAI = [&scene](TestCreature& c) -> std::unique_ptr<UnitAI>
        {
            return std::make_unique<RecordingAI>(&c, scene.GetTimeline(), [&scene]
            {
                return scene.GetElapsed();
            });
        };
        return *this;
    }

    inline TestCreature& CreatureBuilder::Spawn()
    {
        uint32 const n = uint32(m_scene.m_creatures.size());
        CreatureInfo& info = m_scene.m_infos.emplace_back();
        info.Entry = m_entry ? m_entry : 90'000 + n;
        info.Name = m_scene.m_names.emplace_back(m_name).data();
        info.Rank = m_rank;
        info.CreatureType = m_type;
        info.ExperienceMultiplier = 1.0f;
        info.Faction = m_side == Side::Raid ? FACTION_TEMPLATE_RAID : FACTION_TEMPLATE_MONSTER;
        info.UnitClass = CLASS_WARRIOR;
        info.SpeedWalk = info.SpeedRun = 1.0f;
        info.Scale = 1.0f;

        TestCreature& creature = *m_scene.m_creatures.emplace_back(
            std::make_unique<TestCreature>(1'000 + n, info, m_level, m_health, m_x, m_y));
        if (m_makeAI)
            creature.SetAI(m_makeAI(creature));

        bool const melee = m_attackTime != 0ms;
        creature.AI()->SetMeleeEnabled(melee);
        creature.AI()->SetCombatMovement(melee);
        if (melee)
        {
            creature.SetAttackTime(BASE_ATTACK, uint32(m_attackTime.count()));
            creature.SetBaseWeaponDamage(BASE_ATTACK, MINDAMAGE, m_meleeDamage);
            creature.SetBaseWeaponDamage(BASE_ATTACK, MAXDAMAGE, m_meleeDamage);
            creature.UpdateDamagePhysical(BASE_ATTACK);
        }
        return creature;
    }
}

#endif
