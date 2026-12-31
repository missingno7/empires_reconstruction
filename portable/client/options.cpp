#include "options.hpp"

#include <charconv>
#include <definitive/command_line.hpp>
#include <definitive/pack.hpp>

namespace empires {
std::filesystem::path path_from_utf8(std::string_view path)
{
    return std::filesystem::path(
        std::u8string_view(reinterpret_cast<const char8_t*>(path.data()), path.size()));
}

namespace {
template<unsigned Limit> unsigned number(std::string_view text)
{
    unsigned result{};
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || result > Limit)
        throw std::invalid_argument("Invalid number: " + std::string(text));
    return result;
}
}

Options arguments(int argc, char** argv)
{
    using namespace def::cli;
    constexpr Option<Options> table[]{
        {"--assets", assign<&Options::assets>}, {"--saves", assign<&Options::saves>},
        {"--config", assign<&Options::legacy>}, {"--touch", flag<&Options::touch>},
        {"--mute", flag<&Options::mute>}, {"--help", flag<&Options::help>},
        {"--fullscreen", [](Options& o, Arguments&) { o.fullscreen = 1; }},
        {"--windowed", [](Options& o, Arguments&) { o.fullscreen = 0; }},
        {"--music-volume", convert<&Options::music, number<200>>},
        {"--sound-volume", convert<&Options::effects, number<200>>},
        {"--frames", convert<&Options::frames, number<1'000'000>>},
        {"--speaker", [](Options& o, Arguments&) { o.sound = EMPIRES_SPEAKER; }},
        {"--tandy", [](Options& o, Arguments&) { o.sound = EMPIRES_TANDY; }},
        {"--pack", [](Options& o, Arguments& a) { o.packs.push_back(path_from_utf8(a.value())); }},
        {"--export-pack", convert<&Options::export_dir, path_from_utf8>},
        {"--check-pack", convert<&Options::check_dir, path_from_utf8>},
        {"--test-pack", convert<&Options::test_dir, path_from_utf8>},
    };
    Options result;
    Arguments args(argc, argv);
    while (args.more()) {
        const auto arg = args.next();
        if (!apply(table, arg, result, args))
            throw std::invalid_argument("Unknown option: " + std::string(arg));
    }
    def::select_pack_command(result.export_dir, result.check_dir, result.test_dir);
    return result;
}
}
