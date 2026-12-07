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

#ifndef TEST_SUPPORT_DATA_SPELL_ROW_H
#define TEST_SUPPORT_DATA_SPELL_ROW_H

#include "DbcRows.h"
#include "support/world/Clock.h"

#include "Spells/SpellMgr.h"

#include <array>
#include <memory>

namespace MaNGOS::Test
{
    // The range, cast time, duration and radius rows a spell row can point to. They are
    // installed once for the whole run, because auras keep pointers into them.
    struct SpellShapeRows
    {
            static constexpr uint32 Range30Yards = 1;
            static constexpr std::array<Milliseconds, 6> CastTimes {0ms, 1s, 1500ms, 2s, 2500ms, 3s};
            static constexpr std::array<Milliseconds, 9> Durations {5s, 10s, 15s, 20s, 30s, 60s, 2min, 5min, 10min};
            static constexpr std::array<float, 5> Radii {5.0f, 10.0f, 20.0f, 30.0f, 40.0f};

            static void Install()
            {
                InstallDbcRows(sSpellRangeStore, {SpellRangeEntry {Range30Yards, 0.0f, 30.0f, 0}}, [](SpellRangeEntry const& e)
                {
                    return e.ID;
                });
                std::vector<SpellCastTimesEntry> casts;
                for (uint32 i = 0; i < CastTimes.size(); ++i)
                    casts.push_back({i + 1, int32(CastTimes[i].count()), 0, int32(CastTimes[i].count())});
                InstallDbcRows(sSpellCastTimesStore, casts, [](SpellCastTimesEntry const& e)
                {
                    return e.ID;
                });
                std::vector<SpellDurationEntry> durations;
                for (uint32 i = 0; i < Durations.size(); ++i)
                    durations.push_back({i + 1, {int32(Durations[i].count()), 0, int32(Durations[i].count())}});
                InstallDbcRows(sSpellDurationStore, durations, [](SpellDurationEntry const& e)
                {
                    return e.ID;
                });
                std::vector<SpellRadiusEntry> radii;
                for (uint32 i = 0; i < Radii.size(); ++i)
                    radii.push_back({i + 1, Radii[i]});
                InstallDbcRows(sSpellRadiusStore, radii, [](SpellRadiusEntry const& e)
                {
                    return e.ID;
                });
            }

            template<typename T, size_t N>
            static uint32 FindIndex(std::array<T, N> const& values, T value)
            {
                for (uint32 i = 0; i < N; ++i)
                    if (values[i] == value)
                        return i + 1;
                MANGOS_ASSERT(false && "no spell shape row for this value: add it to SpellShapeRows");
                return 0;
            }
    };

    // One spell_template row, built in code. With no setter it is an instant, always-hitting
    // shadow spell with a 30 yard range and no effect.
    //
    // SpellEntry has no usable constructor, so like SQLStorage in production this treats zeroed
    // memory as a SpellEntry. Formally that is undefined behaviour, the same as in production.
    class SpellRow
    {
        public:
            explicit SpellRow(uint32 id) : m_raw(new unsigned char[sizeof(SpellEntry)]())
            {
                GetEntry().Id = id;
                GetEntry().EquippedItemClass = -1;
                GetEntry().rangeIndex = SpellShapeRows::Range30Yards;
                GetEntry().CastingTimeIndex = SpellShapeRows::FindIndex(SpellShapeRows::CastTimes, 0ms);
                GetEntry().DmgClass = SPELL_DAMAGE_CLASS_MAGIC;
                GetEntry().AttributesEx3 = SPELL_ATTR_EX3_ALWAYS_HIT;
                GetEntry().AttributesEx5 = SPELL_ATTR_EX5_NO_PARTIAL_RESISTS;
                for (float& m : GetEntry().DmgMultiplier)
                    m = 1.0f;
                SetSchool(SPELL_SCHOOL_MASK_SHADOW);
                SetSilenceable(true);
            }
            SpellRow(SpellRow const&) = delete;
            SpellRow& operator=(SpellRow const&) = delete;

            SpellEntry& GetEntry() { return *reinterpret_cast<SpellEntry*>(m_raw.get()); }
            SpellEntry const& GetEntry() const { return *reinterpret_cast<SpellEntry const*>(m_raw.get()); }
            uint32 GetId() const { return GetEntry().Id; }

            SpellRow& SetSchool(SpellSchoolMask mask)
            {
                GetEntry().SchoolMask = mask;
                return *this;
            }
            SpellRow& SetSilenceable(bool silenceable)
            {
                GetEntry().PreventionType = silenceable ? SPELL_PREVENTION_TYPE_SILENCE : SPELL_PREVENTION_TYPE_NONE;
                return *this;
            }
            SpellRow& SetCastTime(Milliseconds time)
            {
                GetEntry().CastingTimeIndex = SpellShapeRows::FindIndex(SpellShapeRows::CastTimes, time);
                return *this;
            }
            SpellRow& SetDuration(Milliseconds time)
            {
                GetEntry().DurationIndex = SpellShapeRows::FindIndex(SpellShapeRows::Durations, time);
                return *this;
            }
            SpellRow& SetRecovery(Milliseconds time)
            {
                GetEntry().RecoveryTime = uint32(time.count());
                return *this;
            }
            SpellRow& SetCategory(uint32 category, Milliseconds time)
            {
                GetEntry().Category = category;
                GetEntry().CategoryRecoveryTime = uint32(time.count());
                return *this;
            }
            SpellRow& SetGlobalCooldown(uint32 category, Milliseconds time)
            {
                GetEntry().StartRecoveryCategory = category;
                GetEntry().StartRecoveryTime = uint32(time.count());
                return *this;
            }
            SpellRow& SetEffect(SpellEffectIndex i, uint32 effect, uint32 targetA, int32 amount)
            {
                GetEntry().Effect[i] = effect;
                GetEntry().EffectImplicitTargetA[i] = targetA;
                GetEntry().EffectBasePoints[i] = amount - 1;       // value = base points + one die of 1
                GetEntry().EffectBaseDice[i] = 1;
                GetEntry().EffectDieSides[i] = 1;
                return *this;
            }
            SpellRow& SetDirectDamage(int32 amount) { return SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_SCHOOL_DAMAGE, TARGET_UNIT_ENEMY, amount); }
            SpellRow& SetPeriodicDamage(int32 perTick, Milliseconds period, Milliseconds duration)
            {
                SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, perTick);
                GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_PERIODIC_DAMAGE;
                GetEntry().EffectAmplitude[EFFECT_INDEX_0] = uint32(period.count());
                return SetDuration(duration);
            }
            // Hits every enemy within the radius around the caster instead of one target.
            SpellRow& SetAreaAroundCaster(float radius = 40.0f, SpellEffectIndex i = EFFECT_INDEX_0)
            {
                GetEntry().EffectImplicitTargetA[i] = TARGET_LOCATION_CASTER_SRC;
                GetEntry().EffectImplicitTargetB[i] = TARGET_ENUM_UNITS_ENEMY_AOE_AT_SRC_LOC;
                GetEntry().EffectRadiusIndex[i] = SpellShapeRows::FindIndex(SpellShapeRows::Radii, radius);
                return *this;
            }

        private:
            std::unique_ptr<unsigned char[]> m_raw;
    };
}

#endif
