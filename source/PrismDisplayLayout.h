#pragma once

#include <optional>

namespace prismUi
{
// Presentation only: no effect parameters or sequencer power changes.
// Expansion is a preference. Opening the sequencer temporarily suspends
// the enlarged graph, but hiding it restores that preference.
struct DisplayLayout
{
    static constexpr int collapsedHeight = 376;
    static constexpr int expandedHeight = 630;
    static constexpr int sequencerSpace = expandedHeight - collapsedHeight;
    static constexpr int normalGraphHeight = 270;

    bool sequencerOpen = false;         // remembered normal-mode visibility
    bool expansionPreferred = false;    // toolbar toggle, even during preview
    bool sequencerPreview = false;      // temporary override of expansion

    constexpr void normalise() noexcept
    {
        if (!expansionPreferred) sequencerPreview = false;
        if (sequencerPreview) sequencerOpen = true;
    }

    constexpr bool graphExpanded() const noexcept { return expansionPreferred && !sequencerPreview; }
    constexpr bool sequencerVisible() const noexcept
    {
        return expansionPreferred ? sequencerPreview : sequencerOpen;
    }
    constexpr int graphExtraHeight() const noexcept { return graphExpanded() ? sequencerSpace : 0; }
    constexpr int graphHeight() const noexcept { return normalGraphHeight + graphExtraHeight(); }
    constexpr int editorHeight() const noexcept
    {
        return (sequencerVisible() || graphExpanded()) ? expandedHeight : collapsedHeight;
    }

    constexpr bool setGraphExpanded(bool expand) noexcept
    {
        if (expansionPreferred == expand) return false;
        expansionPreferred = expand;
        sequencerPreview = false;
        return true;
    }

    constexpr bool setSequencerOpen(bool open) noexcept
    {
        if (sequencerVisible() == open) return false;
        sequencerOpen = open;
        sequencerPreview = expansionPreferred && open;
        return true;
    }
};

// Owned by the processor and accessed only on the message thread. A host
// may destroy and recreate its editor when switching tabs. Remember this
// instance's choice instead of rereading another instance's GUI defaults.
class DisplayLayoutMemory
{
public:
    DisplayLayout restore(DisplayLayout defaults) noexcept
    {
        if (!lastLayout.has_value()) remember(defaults);
        return *lastLayout;
    }

    void remember(DisplayLayout current) noexcept
    {
        current.normalise();
        lastLayout = current;
    }

private:
    std::optional<DisplayLayout> lastLayout;
};
}
