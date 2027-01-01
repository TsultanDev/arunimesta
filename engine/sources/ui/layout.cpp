module;
#include <cstdint>

module aru.ui;

import aru.core;
import :Types;
import :Layout;

namespace aru::ui {
    namespace {
        [[nodiscard]] float maxFloat(float a, float b) noexcept {
            return (a > b) ? a : b;
        }
    }

    void LayoutTree::clear() noexcept {
        nodes.clear();
        openStack.clear();
        rootClipBounds = {};
    }

    uint32_t LayoutTree::beginNode(const LayoutNodeDesc& desc, aru::math::Vec2 intrinsicSize) {
        const uint32_t index = addLeaf(desc, intrinsicSize);
        openStack.push_back(index);
        return index;
    }

    uint32_t LayoutTree::addLeaf(const LayoutNodeDesc& desc, aru::math::Vec2 intrinsicSize) {
        LayoutNode newNode{};
        newNode.desc          = desc;
        newNode.intrinsicSize = intrinsicSize;

        const uint32_t index = static_cast<uint32_t>(nodes.size());
        if (!openStack.empty()) {
            const uint32_t parentIndex = openStack.back();
            newNode.parent             = parentIndex;
            LayoutNode& parentNode     = nodes[parentIndex];
            if (parentNode.firstChild == aru::base::invalid_index) {
                parentNode.firstChild = index;
                parentNode.lastChild  = index;
            }
            else {
                nodes[parentNode.lastChild].nextSibling = index;
                parentNode.lastChild                    = index;
            }
        }

        nodes.push_back(newNode);
        return index;
    }

    bool LayoutTree::endNode() noexcept {
        if (openStack.empty()) {
            return false;
        }
        openStack.pop_back();
        return true;
    }

    void LayoutTree::measureNode(uint32_t index) noexcept {
        const LayoutNodeDesc desc      = nodes[index].desc;
        const bool           isRow     = (desc.direction == LayoutDirection::Row);
        uint32_t             childIdx  = nodes[index].firstChild;
        uint32_t             childCnt  = 0u;
        float                mainSum   = 0.0f;
        float                crossMax  = 0.0f;

        while (childIdx != aru::base::invalid_index) {
            measureNode(childIdx);
            if (!nodes[childIdx].desc.isFloating) {
                const aru::math::Vec2 childSize = nodes[childIdx].measuredSize;
                if (isRow) {
                    mainSum += childSize.x;
                    crossMax = maxFloat(crossMax, childSize.y);
                }
                else {
                    mainSum += childSize.y;
                    crossMax = maxFloat(crossMax, childSize.x);
                }
                ++childCnt;
            }
            childIdx = nodes[childIdx].nextSibling;
        }

        if (childCnt > 1u) {
            mainSum += desc.gap * static_cast<float>(childCnt - 1u);
        }

        const float padX     = desc.padding.horizontalTotal();
        const float padY     = desc.padding.verticalTotal();
        const float contentW = (isRow ? mainSum : crossMax) + padX;
        const float contentH = (isRow ? crossMax : mainSum) + padY;

        LayoutNode& current     = nodes[index];
        current.contentMainSize = mainSum + (isRow ? padX : padY);
        if (desc.width.mode == SizeMode::Fixed) {
            current.measuredSize.x = aru::math::clamp(desc.width.value, desc.width.minSize, desc.width.maxSize);
        }
        else {
            const float rawW       = maxFloat(current.intrinsicSize.x, contentW);
            current.measuredSize.x = aru::math::clamp(rawW, desc.width.minSize, desc.width.maxSize);
        }

        if (desc.height.mode == SizeMode::Fixed) {
            current.measuredSize.y = aru::math::clamp(desc.height.value, desc.height.minSize, desc.height.maxSize);
        }
        else if (desc.scrollableY && !isRow) {
            current.measuredSize.y = aru::math::clamp(maxFloat(current.intrinsicSize.y, desc.height.minSize), desc.height.minSize, desc.height.maxSize);
        }
        else {
            const float rawH       = maxFloat(current.intrinsicSize.y, contentH);
            current.measuredSize.y = aru::math::clamp(rawH, desc.height.minSize, desc.height.maxSize);
        }
    }

    void LayoutTree::arrangeNode(uint32_t index, aru::math::Rect rect, aru::math::Rect parentClip) noexcept {
        nodes[index].computedRect = rect;
        const aru::math::Rect clip = nodes[index].desc.clipsChildren ? parentClip.intersect(rect) : parentClip;
        nodes[index].clipRect      = clip;

        const uint32_t firstChild = nodes[index].firstChild;
        if (firstChild == aru::base::invalid_index) {
            return;
        }

        const LayoutNodeDesc desc       = nodes[index].desc;
        const bool           isRow      = (desc.direction == LayoutDirection::Row);
        const aru::math::Rect inner     = rect.inset(desc.padding);
        const float          mainAvail  = isRow ? inner.width : inner.height;
        const float          crossAvail = isRow ? inner.height : inner.width;

        uint32_t childCount = 0u;
        for (uint32_t c = firstChild; c != aru::base::invalid_index; c = nodes[c].nextSibling) {
            if (!nodes[c].desc.isFloating) {
                ++childCount;
            }
        }

        const float totalGap   = (childCount > 1u) ? (desc.gap * static_cast<float>(childCount - 1u)) : 0.0f;
        const float usableMain = maxFloat(0.0f, mainAvail - totalGap);
        float       remaining  = usableMain;
        uint32_t    unlocked   = 0u;

        // Pass 2a: Assign Fixed, Fit, and Fraction children; store tentative main size in
        // child.computedRect.width and lock flag (1.0f = locked, 0.0f = fill) in computedRect.height.
        for (uint32_t c = firstChild; c != aru::base::invalid_index; c = nodes[c].nextSibling) {
            LayoutNode& child = nodes[c];
            if (child.desc.isFloating) {
                continue;
            }
            const SizeSpec& mainSpec = isRow ? child.desc.width : child.desc.height;
            const float     measured = isRow ? child.measuredSize.x : child.measuredSize.y;

            switch (mainSpec.mode) {
                case SizeMode::Fixed: {
                    const float size          = aru::math::clamp(mainSpec.value, mainSpec.minSize, mainSpec.maxSize);
                    child.computedRect.width  = size;
                    child.computedRect.height = 1.0f;
                    remaining -= size;
                    break;
                }
                case SizeMode::Fit: {
                    const float size          = aru::math::clamp(measured, mainSpec.minSize, mainSpec.maxSize);
                    child.computedRect.width  = size;
                    child.computedRect.height = 1.0f;
                    remaining -= size;
                    break;
                }
                case SizeMode::Fraction: {
                    const float raw           = usableMain * aru::math::clamp(mainSpec.value, 0.0f, 1.0f);
                    const float size          = aru::math::clamp(raw, mainSpec.minSize, mainSpec.maxSize);
                    child.computedRect.width  = size;
                    child.computedRect.height = 1.0f;
                    remaining -= size;
                    break;
                }
                case SizeMode::Fill:
                default: {
                    child.computedRect.width  = 0.0f;
                    child.computedRect.height = 0.0f;
                    ++unlocked;
                    break;
                }
            }
        }

        // Pass 2b: Water-fill remaining space across unlocked Fill children respecting min/max constraints.
        while (unlocked > 0u) {
            float totalWeight = 0.0f;
            for (uint32_t c = firstChild; c != aru::base::invalid_index; c = nodes[c].nextSibling) {
                const LayoutNode& child = nodes[c];
                if (!child.desc.isFloating && child.computedRect.height == 0.0f) {
                    const SizeSpec& mainSpec = isRow ? child.desc.width : child.desc.height;
                    totalWeight += maxFloat(0.0f, mainSpec.value);
                }
            }

            const float availForFill = maxFloat(0.0f, remaining);
            bool        anyLocked    = false;

            for (uint32_t c = firstChild; c != aru::base::invalid_index; c = nodes[c].nextSibling) {
                LayoutNode& child = nodes[c];
                if (child.desc.isFloating || child.computedRect.height != 0.0f) {
                    continue;
                }
                const SizeSpec& mainSpec = isRow ? child.desc.width : child.desc.height;
                const float     weight   = maxFloat(0.0f, mainSpec.value);
                const float     share    = (totalWeight > 0.0f) ? (availForFill * (weight / totalWeight)) : 0.0f;
                const float     clamped  = aru::math::clamp(share, mainSpec.minSize, mainSpec.maxSize);

                if (clamped != share) {
                    child.computedRect.width  = clamped;
                    child.computedRect.height = 1.0f;
                    remaining -= clamped;
                    --unlocked;
                    anyLocked = true;
                }
                else {
                    child.computedRect.width = share;
                }
            }

            if (!anyLocked) {
                break;
            }
        }

        // Pass 2c: Place each non-floating child and recurse.
        float cursor = isRow ? inner.x : (desc.scrollableY ? (inner.y - desc.scrollOffsetY) : inner.y);
        for (uint32_t c = firstChild; c != aru::base::invalid_index; c = nodes[c].nextSibling) {
            if (nodes[c].desc.isFloating) {
                continue;
            }
            const float     childMain = nodes[c].computedRect.width;
            const SizeSpec& crossSpec = isRow ? nodes[c].desc.height : nodes[c].desc.width;
            const float     measuredC = isRow ? nodes[c].measuredSize.y : nodes[c].measuredSize.x;

            float childCross = 0.0f;
            switch (crossSpec.mode) {
                case SizeMode::Fixed:
                    childCross = aru::math::clamp(crossSpec.value, crossSpec.minSize, crossSpec.maxSize);
                    break;
                case SizeMode::Fraction:
                    childCross = aru::math::clamp(crossAvail * aru::math::clamp(crossSpec.value, 0.0f, 1.0f), crossSpec.minSize, crossSpec.maxSize);
                    break;
                case SizeMode::Fit:
                    childCross = aru::math::clamp(measuredC, crossSpec.minSize, crossSpec.maxSize);
                    break;
                case SizeMode::Fill:
                default:
                    if (desc.crossAlign == LayoutAlign::Stretch) {
                        childCross = aru::math::clamp(crossAvail, crossSpec.minSize, crossSpec.maxSize);
                    }
                    else {
                        const float preferred = (measuredC > 0.0f) ? measuredC : crossAvail;
                        childCross            = aru::math::clamp(preferred, crossSpec.minSize, crossSpec.maxSize);
                    }
                    break;
            }

            float crossOffset = 0.0f;
            switch (desc.crossAlign) {
                case LayoutAlign::Center:
                    crossOffset = (crossAvail - childCross) * 0.5f;
                    break;
                case LayoutAlign::End:
                    crossOffset = crossAvail - childCross;
                    break;
                case LayoutAlign::Start:
                case LayoutAlign::Stretch:
                default:
                    crossOffset = 0.0f;
                    break;
            }

            const aru::math::Rect childRect = isRow
                ? aru::math::Rect{cursor, inner.y + crossOffset, childMain, childCross}
                : aru::math::Rect{inner.x + crossOffset, cursor, childCross, childMain};

            cursor += childMain + desc.gap;
            arrangeNode(c, childRect, clip);
        }

        // Pass 2d: Arrange floating overlay children independently against root clip bounds.
        for (uint32_t c = firstChild; c != aru::base::invalid_index; c = nodes[c].nextSibling) {
            if (nodes[c].desc.isFloating) {
                const aru::math::Rect floatingRect = nodes[c].desc.floatingRect;
                arrangeNode(c, floatingRect, rootClipBounds);
            }
        }
    }

    void LayoutTree::solve(aru::math::Rect rootBounds) noexcept {
        rootClipBounds = rootBounds;
        if (nodes.empty()) {
            return;
        }
        measureNode(0u);
        arrangeNode(0u, rootBounds, rootBounds);
    }

    uint32_t LayoutTree::nodeCount() const noexcept {
        return static_cast<uint32_t>(nodes.size());
    }

    const LayoutNode* LayoutTree::node(uint32_t index) const noexcept {
        if (index >= nodes.size()) {
            return nullptr;
        }
        return &nodes[index];
    }

    LayoutNode* LayoutTree::nodeMutable(uint32_t index) noexcept {
        if (index >= nodes.size()) {
            return nullptr;
        }
        return &nodes[index];
    }

    const LayoutNode* LayoutTree::findById(WidgetId id) const noexcept {
        if (!id.isValid()) {
            return nullptr;
        }
        for (const LayoutNode& item : nodes) {
            if (item.desc.id == id) {
                return &item;
            }
        }
        return nullptr;
    }
}
