#include "pages/rows.h"

#include "xt/features/catalog.h"
#include "xt/features/game.h"

#include <cmath>
#include <format>
#include <memory>
#include <utility>

namespace tdgm::pages
{
    namespace
    {
        void Lock(xt::Feature* row, locks::Missing missing, bool cosmetic)
        {
            if (cosmetic)
                locks::Cosmetic(row, missing);
            else
                locks::Gameplay(row, missing);
        }

        // 41073 reads as 41,073.
        std::string Grouped(std::int64_t value)
        {
            std::string text = std::to_string(value);
            const std::size_t first = value < 0 ? 1 : 0;
            for (std::size_t at = text.size(); at > first + 3; at -= 3)
                text.insert(at - 3, 1, ',');
            return text;
        }
    }

    std::string Shown(const std::optional<game::readout::Value>& value)
    {
        if (!value)
            return {};
        if (value->percent)
            return Grouped(value->value) + "%";
        if (value->max)
            return Grouped(value->value) + " / " + Grouped(*value->max);
        return Grouped(value->value);
    }

    std::string GameAtOne(float value)
    {
        return std::fabs(value - 1.0f) < 0.05f ? std::string("Game") : std::format("{:.1f}x", value);
    }

    xt::Toggle* Switch(const char* id, const char* label, const char* help, bool (*apply)(bool), locks::Missing missing,
        bool cosmetic)
    {
        auto* row = xt::catalog::Make<xt::Toggle>(id, label, help);
        Bind(row, apply);
        Lock(row, missing, cosmetic);
        return row;
    }

    xt::Slider* Scale(const char* id, const char* label, const char* help, float min, float max, float step,
        float initial, const char* unit, bool (*apply)(float), locks::Missing missing, bool cosmetic)
    {
        auto* row = xt::catalog::Make<xt::Slider>(id, label, help, min, max, step, initial, unit);
        if (apply)
            Bind(row, apply);
        Lock(row, missing, cosmetic);
        return row;
    }

    xt::Button* Act(std::string id, std::string label, std::string help, std::function<Result()> job,
        locks::Missing missing, bool cosmetic)
    {
        // The run flashes on its own row, which only exists once the run is made.
        auto self = std::make_shared<xt::Button*>(nullptr);
        auto* row = xt::catalog::Make<xt::Button>(std::move(id), std::move(label), std::move(help), [self, job = std::move(job)] {
            xt::Button* button = *self;
            xt::game::Post([button, job] {
                const Result result = job();
                button->Flash(result.text, result.failed);
            });
        });
        *self = row;
        Lock(row, missing, cosmetic);
        return row;
    }

    xt::Readout* Stat(std::string id, std::string label, std::function<std::optional<game::readout::Value>()> read,
        locks::Missing missing)
    {
        auto* row = xt::catalog::Make<xt::Readout>(std::move(id), std::move(label), "",
            [read = std::move(read)] { return Shown(read()); });
        locks::Gameplay(row, missing);
        return row;
    }

    void Later(xt::catalog::Page& page, const char* name)
    {
        xt::catalog::AddTab(page, name).empty = [] { return std::string("Not ported yet."); };
    }

    void Reads(xt::Button* row, std::function<std::optional<game::readout::Value>()> read)
    {
        row->read = [read = std::move(read)] { return Shown(read()); };
    }
}
