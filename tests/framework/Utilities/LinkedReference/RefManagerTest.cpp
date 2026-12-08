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

#include "Platform/Define.h"

#include <iterator>    // LinkedList.h uses std::bidirectional_iterator_tag without including it

#include "Utilities/LinkedReference/RefManager.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

namespace
{
    struct Source
    {
            int m_id = 0;
    };

    struct Manager;

    // Shaped like GridReference: the target is the manager, and the link puts the reference into it.
    struct RecordingReference : Reference<Manager, Source>
    {
            ~RecordingReference() override
            {
                if (isValid()) unlink();
            }

            int m_builds = 0;
            int m_targetDestroys = 0;
            int m_sourceDestroys = 0;

            void targetObjectBuildLink() override;
            void targetObjectDestroyLink() override { ++m_targetDestroys; }
            void sourceObjectDestroyLink() override { ++m_sourceDestroys; }
    };

    struct Manager : RefManager<Manager, Source>
    {
    };

    void RecordingReference::targetObjectBuildLink()
    {
        ++m_builds;
        getTarget()->insertFirst(this);
    }

    std::vector<int> SourceIds(Manager& manager)
    {
        std::vector<int> ids;
        for (auto itr = manager.begin(); itr != manager.end(); ++itr)
            ids.push_back(itr->getSource()->m_id);
        return ids;
    }
}

TEST_CASE("Reference starts unlinked", "[unit][framework]")
{
    RecordingReference ref;

    CHECK_FALSE(ref.isValid());
    CHECK(ref.getTarget() == nullptr);
    CHECK(ref.getSource() == nullptr);
}

TEST_CASE("Reference::link joins the manager and keeps both ends", "[unit][framework]")
{
    Manager manager;
    Source source;
    RecordingReference ref;

    ref.link(&manager, &source);

    CHECK(ref.isValid());
    CHECK(ref.getTarget() == &manager);
    CHECK(ref.getSource() == &source);
    CHECK(ref.m_builds == 1);
    CHECK(manager.getFirst() == &ref);
}

TEST_CASE("Reference::link to a null target links nothing", "[unit][framework]")
{
    Source source;
    RecordingReference ref;

    ref.link(nullptr, &source);

    CHECK_FALSE(ref.isValid());
    CHECK(ref.getSource() == nullptr);
    CHECK(ref.m_builds == 0);
}

TEST_CASE("Reference::link again moves the reference to the new manager", "[unit][framework]")
{
    Manager first;
    Manager second;
    Source source;
    RecordingReference ref;

    ref.link(&first, &source);
    ref.link(&second, &source);

    CHECK(ref.getTarget() == &second);
    CHECK(ref.m_builds == 2);
    CHECK(ref.m_targetDestroys == 1);
    CHECK(first.isEmpty());
    CHECK(second.getFirst() == &ref);
}

TEST_CASE("Reference::unlink clears both ends and leaves the manager", "[unit][framework]")
{
    Manager manager;
    Source source;
    RecordingReference ref;
    ref.link(&manager, &source);

    ref.unlink();

    CHECK_FALSE(ref.isValid());
    CHECK(ref.getSource() == nullptr);
    CHECK(ref.m_targetDestroys == 1);
    CHECK(ref.m_sourceDestroys == 0);
    CHECK(manager.isEmpty());
}

TEST_CASE("Reference::unlink on an unlinked reference still calls the target hook", "[unit][framework]")
{
    // GridReference guards its hook with isValid() for this reason.
    RecordingReference ref;

    ref.unlink();

    CHECK(ref.m_targetDestroys == 1);
}

TEST_CASE("Reference::invalidate keeps the source and tells it", "[unit][framework]")
{
    Manager manager;
    Source source;
    RecordingReference ref;
    ref.link(&manager, &source);

    ref.invalidate();

    CHECK_FALSE(ref.isValid());
    CHECK(ref.getSource() == &source);
    CHECK(ref.m_sourceDestroys == 1);
    CHECK(ref.m_targetDestroys == 0);
    CHECK(manager.isEmpty());
}

TEST_CASE("RefManager iterates the newest link first", "[unit][framework]")
{
    Manager manager;
    Source a {1};
    Source b {2};
    Source c {3};
    RecordingReference refA;
    RecordingReference refB;
    RecordingReference refC;

    refA.link(&manager, &a);
    refB.link(&manager, &b);
    refC.link(&manager, &c);

    CHECK(SourceIds(manager) == std::vector<int> {3, 2, 1});
    CHECK(manager.getLast() == &refA);
}

TEST_CASE("RefManager::clearReferences invalidates every reference", "[unit][framework]")
{
    Source a {1};
    Source b {2};
    RecordingReference refA;
    RecordingReference refB;

    {
        Manager manager;
        refA.link(&manager, &a);
        refB.link(&manager, &b);
    }

    CHECK_FALSE(refA.isValid());
    CHECK_FALSE(refB.isValid());
    CHECK(refA.m_sourceDestroys == 1);
    CHECK(refB.m_sourceDestroys == 1);
    CHECK(refA.getSource() == &a);
}
