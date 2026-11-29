#include "TrackTimeline.h"

#include <algorithm>
#include <cmath>

#include "../Midi/MusicalTime.h"

namespace
{

constexpr float rulerHeight = 22.0f;
constexpr float xMargin = 8.0f;
constexpr float handleHitRadius = 9.0f;
constexpr float minPixelsPerBarLine = 14.0f;

const juce::Colour backgroundColour      { 0xff23232a };
const juce::Colour rulerBackgroundColour { 0xff2a2a31 };
const juce::Colour gridColour            { 0xff4a4a55 };
const juce::Colour rulerTextColour       { 0xff8f8f9a };
const juce::Colour regionFillColour      { 0xff2e2e38 };
const juce::Colour regionBorderColour    { 0xff55555f };
const juce::Colour curveColour           { 0xff78d38b };
const juce::Colour selectionColour       { 0xffe8c268 };
const juce::Colour hintColour            { 0xff8f8f9a };

} // namespace

TrackTimeline::TrackTimeline() = default;

void TrackTimeline::setTimelineData (std::vector<TimelineRegion> regionsIn,
                                     double bpmIn,
                                     std::optional<std::pair<double, double>> restoredSelection)
{
    regions = std::move (regionsIn);
    bpm = bpmIn;
    hasRegions = ! regions.empty();
    refreshViewRange();

    if (restoredSelection.has_value())
    {
        // Revive the document-held selection, clamped into the current span
        // (audio may have been re-recorded, split or trimmed since it was
        // made). This is the editor-recreation path: REAPER destroys and
        // recreates plugin windows at will.
        const auto clamped = MusicalTime::clampSelectionIntoSpan (restoredSelection->first,
                                                                  restoredSelection->second,
                                                                  viewStart, viewEnd);

        selectionStart = clamped.first;
        selectionEnd = clamped.second;
        userHasSelected = true;
    }
    else if (! userHasSelected)
    {
        // Untouched selection: the full span — the export then carries
        // every region's curve, exactly like the pre-selection behaviour.
        selectionStart = viewStart;
        selectionEnd = viewEnd;
    }
    else
    {
        // Keep this window's user selection, clamped into the new span.
        const auto clamped = MusicalTime::clampSelectionIntoSpan (selectionStart, selectionEnd,
                                                                  viewStart, viewEnd);

        selectionStart = clamped.first;
        selectionEnd = clamped.second;
    }

    repaint();
}

std::pair<double, double> TrackTimeline::getSelection() const noexcept
{
    return { selectionStart, selectionEnd };
}

void TrackTimeline::refreshViewRange()
{
    if (! hasRegions)
    {
        // Four bars of empty grid so the ruler still reads as a ruler.
        viewStart = 0.0;
        viewEnd = 4.0 * MusicalTime::secondsPerBar (bpm);

        if (viewEnd <= viewStart)
            viewEnd = viewStart + 1.0;

        return;
    }

    auto lo = std::numeric_limits<double>::max();
    auto hi = std::numeric_limits<double>::lowest();

    for (const auto& region : regions)
    {
        lo = std::min (lo, region.startSeconds);
        hi = std::max (hi, region.endSeconds);
    }

    // Half a bar of air each side, so the end handles are grabbable even
    // when an item runs to the edge of the content.
    const auto pad = 0.5 * MusicalTime::secondsPerBar (bpm);

    viewStart = std::max (0.0, lo - pad);
    viewEnd = hi + pad;

    if (viewEnd <= viewStart)
        viewEnd = viewStart + 1.0;
}

juce::Rectangle<float> TrackTimeline::rulerRect() const noexcept
{
    const auto b = getLocalBounds().toFloat();
    return { b.getX(), b.getY(), b.getWidth(), rulerHeight };
}

juce::Rectangle<float> TrackTimeline::laneRect() const noexcept
{
    const auto b = getLocalBounds().toFloat();
    return { b.getX(), b.getY() + rulerHeight, b.getWidth(), b.getHeight() - rulerHeight };
}

double TrackTimeline::xForSeconds (double seconds) const noexcept
{
    const auto span = std::max (viewEnd - viewStart, 1e-9);
    const auto w = std::max ((float) getWidth() - 2.0f * xMargin, 1.0f);

    return xMargin + (seconds - viewStart) / span * w;
}

double TrackTimeline::secondsForX (float x) const noexcept
{
    const auto span = std::max (viewEnd - viewStart, 1e-9);
    const auto w = std::max ((float) getWidth() - 2.0f * xMargin, 1.0f);

    return viewStart + (x - xMargin) / w * span;
}

double TrackTimeline::clampToView (double seconds) const noexcept
{
    return std::clamp (seconds, viewStart, viewEnd);
}

juce::String TrackTimeline::selectionText() const
{
    if (! userHasSelected)
        return "All bars";

    if (selectionEnd <= selectionStart)
        return "No bars";

    // Both handles sit on bar lines (they snap), so the selection covers
    // whole bars: from the bar starting at the start handle up to the bar
    // before the end handle.
    const auto firstBar = MusicalTime::barAtOrBefore (selectionStart, bpm);
    auto lastBar = MusicalTime::barAtOrBefore (selectionEnd, bpm) - 1;

    if (lastBar < firstBar)
        lastBar = firstBar;

    if (lastBar == firstBar)
        return "Bar " + juce::String (firstBar);

    return "Bars " + juce::String (firstBar) + " - " + juce::String (lastBar);
}

void TrackTimeline::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto ruler = rulerRect();
    const auto lane = laneRect();

    g.fillAll (backgroundColour);

    g.setColour (rulerBackgroundColour);
    g.fillRect (ruler);

    // CC-range grid lines across the lane (as the old single-curve preview).
    g.setColour (gridColour);

    for (int cc = 0; cc <= 127; cc += 16)
    {
        const auto y = juce::jmap ((float) cc, 0.0f, 127.0f,
                                   lane.getBottom() - 4.0f, lane.getY() + 4.0f);
        g.drawHorizontalLine (juce::roundToInt (y), b.getX() + 2.0f, b.getRight() - 2.0f);
    }

    // Bar grid + numbers. Lines thin out when bars get narrower than the
    // label needs, so the ruler never becomes a solid stripe.
    const auto spb = MusicalTime::secondsPerBar (bpm);

    if (spb > 0.0)
    {
        const auto pxPerBar = std::max ((float) ((b.getWidth() - 2.0f * xMargin) * spb
                                                  / std::max (viewEnd - viewStart, 1e-9)),
                                        1e-3f);
        const auto barStep = std::max (1, (int) std::ceil (minPixelsPerBarLine / pxPerBar));
        const auto firstBar = MusicalTime::barAtOrBefore (viewStart, bpm);

        g.setFont (juce::FontOptions (11.0f));

        for (int bar = firstBar; ; bar += barStep)
        {
            const auto barSeconds = MusicalTime::barStartSeconds (bar, bpm);

            if (barSeconds > viewEnd)
                break;

            const auto x = (float) xForSeconds (barSeconds);

            g.setColour (gridColour);
            g.drawVerticalLine (juce::roundToInt (x), ruler.getBottom(), b.getBottom());

            g.setColour (rulerTextColour);
            g.drawText (juce::String (bar),
                        juce::Rectangle<float> (x + 2.0f, ruler.getY(), 44.0f, rulerHeight),
                        juce::Justification::centredLeft);
        }
    }

    // One block per audio item, its baked curve inside (times are
    // region-relative: draw at the item's timeline start + t).
    for (const auto& region : regions)
    {
        const auto x0 = (float) xForSeconds (region.startSeconds);
        const auto x1 = (float) xForSeconds (region.endSeconds);

        auto block = juce::Rectangle<float> (x0, lane.getY() + 2.0f,
                                             std::max (x1 - x0, 1.0f),
                                             lane.getHeight() - 4.0f);

        g.setColour (regionFillColour);
        g.fillRect (block);

        g.setColour (regionBorderColour);
        g.drawRect (block, 1.0f);

        if (region.curve.empty())
        {
            g.setColour (hintColour);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText ("not baked", block, juce::Justification::centred);
            continue;
        }

        const auto yForCc = [block] (float cc)
        {
            return juce::jmap (cc, 0.0f, 127.0f, block.getBottom() - 3.0f, block.getY() + 3.0f);
        };

        juce::Path path;
        auto first = true;

        for (const auto& point : region.curve)
        {
            const auto x = (float) xForSeconds (region.startSeconds + point.timeSeconds);
            const auto y = yForCc (point.energy);

            if (first)
            {
                path.startNewSubPath (x, y);
                first = false;
            }
            else
            {
                path.lineTo (x, y);
            }
        }

        g.setColour (curveColour);
        g.strokePath (path, juce::PathStrokeType (2.0f));
    }

    if (! hasRegions)
    {
        g.setColour (hintColour);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText ("No audio items on this track - press Bake after recording",
                    lane.toType<int>(), juce::Justification::centred);
    }

    // The selection: a band on the ruler, boundary lines through the view,
    // triangle handles on the ruler line, and the bar readout.
    const auto selX0 = (float) xForSeconds (selectionStart);
    const auto selX1 = (float) xForSeconds (selectionEnd);

    g.setColour (selectionColour.withAlpha (0.22f));
    g.fillRect (juce::Rectangle<float> (selX0, ruler.getY(), std::max (selX1 - selX0, 0.0f), rulerHeight));

    g.setColour (selectionColour.withAlpha (0.9f));
    g.drawVerticalLine (juce::roundToInt (selX0), ruler.getY(), b.getBottom());
    g.drawVerticalLine (juce::roundToInt (selX1), ruler.getY(), b.getBottom());

    g.setColour (selectionColour);

    for (const auto handleX : { selX0, selX1 })
    {
        juce::Path triangle;
        triangle.addTriangle ({ handleX - 5.0f, ruler.getY() + 3.0f },
                              { handleX + 5.0f, ruler.getY() + 3.0f },
                              { handleX, ruler.getBottom() - 2.0f });
        g.fillPath (triangle);
    }

    g.setFont (juce::FontOptions (12.0f));
    g.drawText (selectionText(),
                juce::Rectangle<float> (b.getRight() - 160.0f, ruler.getY(), 155.0f, rulerHeight),
                juce::Justification::centredRight);
}

TrackTimeline::DragTarget TrackTimeline::hitTest (float x) const
{
    const auto startX = (float) xForSeconds (selectionStart);
    const auto endX = (float) xForSeconds (selectionEnd);

    if (std::abs (x - startX) <= handleHitRadius)
        return DragTarget::selectionStart;

    if (std::abs (x - endX) <= handleHitRadius)
        return DragTarget::selectionEnd;

    return DragTarget::none;
}

void TrackTimeline::mouseDown (const juce::MouseEvent& event)
{
    // Handles live on the ruler ("the bars line"), as requested.
    if (event.position.y > rulerRect().getBottom() + 4.0f)
        return;

    auto target = hitTest (event.position.x);

    if (target == DragTarget::none)
    {
        // A click between the handles jumps the nearer one to the clicked
        // bar line — a shortcut for coarse selection.
        const auto startX = (float) xForSeconds (selectionStart);
        const auto endX = (float) xForSeconds (selectionEnd);

        target = (std::abs (event.position.x - startX) <= std::abs (event.position.x - endX))
                     ? DragTarget::selectionStart
                     : DragTarget::selectionEnd;

        updateSelectionFromDrag (target, event.position.x);
    }

    dragTarget = target;
}

void TrackTimeline::mouseDrag (const juce::MouseEvent& event)
{
    if (dragTarget == DragTarget::none)
        return;

    // Only x matters; y may wander off the ruler mid-drag.
    updateSelectionFromDrag (dragTarget, event.position.x);
}

void TrackTimeline::mouseMove (const juce::MouseEvent& event)
{
    const auto overHandle = event.position.y <= rulerRect().getBottom() + 4.0f
                            && hitTest (event.position.x) != DragTarget::none;

    setMouseCursor (overHandle ? juce::MouseCursor::LeftRightResizeCursor
                               : juce::MouseCursor::NormalCursor);
}

void TrackTimeline::mouseUp (const juce::MouseEvent&)
{
    dragTarget = DragTarget::none;
}

void TrackTimeline::updateSelectionFromDrag (DragTarget target, float x)
{
    const auto snapped = clampToView (MusicalTime::snapToBarStart (secondsForX (x), bpm));

    // Handles cannot cross each other.
    if (target == DragTarget::selectionStart)
        selectionStart = std::min (snapped, selectionEnd);
    else
        selectionEnd = std::max (snapped, selectionStart);

    userHasSelected = true;

    // Persist through the owning editor: the selection must survive REAPER
    // recreating this window.
    if (onSelectionChanged)
        onSelectionChanged (selectionStart, selectionEnd);

    repaint();
}
