//  SPDX-License-Identifier: MIT
//
//  ES-DE Frontend
//  CardCaption.h
//
//  Optional caption overlay drawn on top of carousel and grid cards.
//

#ifndef ES_CORE_COMPONENTS_PRIMARY_CARD_CAPTION_H
#define ES_CORE_COMPONENTS_PRIMARY_CARD_CAPTION_H

#if defined(RETRODECK)

#include "ThemeData.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "resources/Font.h"
#include "utils/FileSystemUtil.h"
#include "utils/LocalizationUtil.h"
#include "utils/TimeUtil.h"

#include <memory>
#include <string>
#include <type_traits>

class FileData;

class CardCaption
{
public:
    struct Entry {
        std::unique_ptr<TextComponent> title;
        std::unique_ptr<TextComponent> subtitle;
        std::string titleValue;
        std::string releaseDate;
        std::string genre;
        bool hasSubtitle {false};
        bool selected {false};
    };

    void applyTheme(const ThemeData::ThemeElement* elem,
                    const glm::vec2& size,
                    const std::shared_ptr<Font>& font,
                    float scale)
    {
        mEnabled = elem->has("caption") && elem->get<bool>("caption");
        if (!mEnabled)
            return;

        mSize = glm::round(size);
        mFont = font;
        const float screenHeight {Renderer::getScreenHeight()};
        float subtitleSize {font->getSize() * 0.62f};
        if (elem->has("captionSubtitleFontSize"))
            subtitleSize = glm::clamp(elem->get<float>("captionSubtitleFontSize"), 0.005f, 0.2f) *
                           screenHeight * scale;
        mSubtitleFont = Font::get(subtitleSize, font->getPath());

        if (elem->has("captionHeight"))
            mHeight = glm::clamp(elem->get<float>("captionHeight"), 0.1f, 0.8f);
        if (elem->has("captionPadding"))
            mPadding = glm::clamp(elem->get<float>("captionPadding"), 0.0f, 0.4f);
        if (elem->has("captionColor"))
            mColor = elem->get<unsigned int>("captionColor");
        mSelectedColor = elem->has("captionSelectedColor") ?
                             elem->get<unsigned int>("captionSelectedColor") :
                             mColor;
        if (elem->has("captionSubtitleColor"))
            mSubtitleColor = elem->get<unsigned int>("captionSubtitleColor");
        mSubtitleSelectedColor = elem->has("captionSubtitleSelectedColor") ?
                                     elem->get<unsigned int>("captionSubtitleSelectedColor") :
                                     mSubtitleColor;

        mOverlay = loadImage(elem, "captionOverlay");
        mDefaultBorder = loadImage(elem, "captionDefaultBorder");
    }

    // Draws the caption for a carousel or grid list entry when it shows a game image.
    template <typename ListEntry>
    void render(const glm::mat4& parentTrans, ListEntry& listEntry, bool selected, float opacity)
    {
        if constexpr (std::is_same_v<decltype(listEntry.object), FileData*>) {
            auto& data = listEntry.data;
            const auto type {listEntry.object->getType()};
            if (!mEnabled || data.imagePath.empty() || type == PLACEHOLDER)
                return;

            const glm::mat4 trans {parentTrans * data.item->getTransform()};
            const bool folder {type == FOLDER};
            const std::string& releaseDate {listEntry.object->metadata.get("releasedate")};
            const std::string& genre {listEntry.object->metadata.get("genre")};

            if (!data.caption) {
                data.caption = create();
                updateSubtitle(*data.caption, releaseDate, genre, folder);
            }
            Entry& entry {*data.caption};

            if (entry.titleValue != listEntry.name) {
                entry.titleValue = listEntry.name;
                entry.title->setText(listEntry.name);
            }
            if (entry.releaseDate != releaseDate || entry.genre != genre)
                updateSubtitle(entry, releaseDate, genre, folder);

            if (entry.selected != selected) {
                entry.selected = selected;
                entry.title->setColor(selected ? mSelectedColor : mColor);
                entry.subtitle->setColor(selected ? mSubtitleSelectedColor : mSubtitleColor);
            }

            if (mOverlay && !folder) {
                mOverlay->setOpacity(opacity);
                mOverlay->render(trans);
            }
            if (mDefaultBorder && data.imagePath == data.defaultImagePath) {
                mDefaultBorder->setOpacity(opacity);
                mDefaultBorder->render(trans);
            }
            entry.title->setOpacity(opacity);
            entry.title->render(trans);
            if (entry.hasSubtitle) {
                entry.subtitle->setOpacity(opacity);
                entry.subtitle->render(trans);
            }
        }
    }

private:
    std::unique_ptr<ImageComponent> loadImage(const ThemeData::ThemeElement* elem,
                                              const std::string& property) const
    {
        if (!elem->has(property))
            return nullptr;
        const std::string& path {elem->get<std::string>(property)};
        if (!Utils::FileSystem::exists(path))
            return nullptr;
        auto image = std::make_unique<ImageComponent>(false, false);
        image->setLinearInterpolation(true);
        image->setMipmapping(true);
        image->setResize(mSize);
        image->setImage(path);
        return image;
    }

    std::shared_ptr<Entry> create() const
    {
        auto entry = std::make_shared<Entry>();
        const float padding {mSize.x * mPadding};
        const float width {mSize.x - padding * 2.0f};
        auto make = [&](const std::shared_ptr<Font>& font, unsigned int color) {
            auto text = std::make_unique<TextComponent>(
                "", font, color, ALIGN_LEFT, ALIGN_CENTER, glm::ivec2 {0, 0},
                glm::vec3 {padding, 0.0f, 0.0f}, glm::vec2 {width, font->getHeight(1.2f)},
                0x00000000, 1.2f);
            text->setRemoveLineBreaks(true);
            return text;
        };
        entry->title = make(mFont, mColor);
        entry->subtitle = make(mSubtitleFont, mSubtitleColor);
        return entry;
    }

    void updateSubtitle(Entry& entry,
                        const std::string& releaseDate,
                        const std::string& genre,
                        bool folder) const
    {
        entry.releaseDate = releaseDate;
        entry.genre = genre;
        const std::string subtitle {makeSubtitle(releaseDate, genre, folder)};
        entry.hasSubtitle = !subtitle.empty();
        entry.subtitle->setText(subtitle);

        const float padding {mSize.x * mPadding};
        const float band {mSize.y * mHeight};
        const float titleHeight {entry.title->getSize().y};
        const float subtitleHeight {entry.hasSubtitle ? entry.subtitle->getSize().y : 0.0f};
        const float gap {entry.hasSubtitle ? mSubtitleFont->getSize() * 0.35f : 0.0f};
        const float total {titleHeight + gap + subtitleHeight};
        const float top {mSize.y - band + (band - total) / 2.0f};
        entry.title->setPosition(padding, top);
        entry.subtitle->setPosition(padding, top + titleHeight + gap);
    }

    static std::string makeSubtitle(const std::string& releaseDate,
                                    const std::string& genre,
                                    bool folder)
    {
        std::string subtitle;
        if (!releaseDate.empty()) {
            const Utils::Time::DateTime date {releaseDate};
            if (date.getTime() != 0)
                subtitle = std::to_string(date.getTimeStruct().tm_year + 1900);
        }
        if (!genre.empty() && genre != "unknown") {
            if (!subtitle.empty())
                subtitle.append(" \xC2\xB7 ");
            subtitle.append(genre);
        }
        if (subtitle.empty() && folder)
            subtitle = _("Folder");
        return subtitle;
    }

    bool mEnabled {false};
    glm::vec2 mSize {0.0f, 0.0f};
    float mHeight {0.3f};
    float mPadding {0.09f};
    std::shared_ptr<Font> mFont;
    std::shared_ptr<Font> mSubtitleFont;
    unsigned int mColor {0xFFFFFFFF};
    unsigned int mSelectedColor {0xFFFFFFFF};
    unsigned int mSubtitleColor {0xBBBBBBFF};
    unsigned int mSubtitleSelectedColor {0xBBBBBBFF};
    std::unique_ptr<ImageComponent> mOverlay;
    std::unique_ptr<ImageComponent> mDefaultBorder;
};

#endif // RETRODECK

#endif // ES_CORE_COMPONENTS_PRIMARY_CARD_CAPTION_H
