#include "Rules.h"

std::uint16_t maskFromDigits(const std::string& digits)
{
    std::uint16_t mask = 0;
    for (char c : digits)
        if (c >= '0' && c <= '8') mask |= static_cast<std::uint16_t>(1u << (c - '0'));
    return mask;
}

static std::string digitsFromMask(std::uint16_t mask)
{
    std::string digits;
    for (int n = 0; n <= 8; ++n)
        if ((mask >> n) & 1) digits += static_cast<char>('0' + n);
    return digits;
}

std::string Rule::birthDigits() const { return digitsFromMask(birth); }
std::string Rule::survivalDigits() const { return digitsFromMask(survival); }
std::string Rule::notation() const { return "B" + birthDigits() + "/S" + survivalDigits(); }

namespace {

StartSpec random(int density) { return { StartMode::Random, density }; }
const StartSpec seed = { StartMode::Seed, 35 };
const StartSpec cluster = { StartMode::Cluster, 35 };

std::vector<Rule> buildPresets()
{
    std::vector<Rule> presets;
    auto add = [&](const char* category, const char* name, const char* birth, const char* survival,
                   StartSpec start, const char* description) {
        Rule rule;
        rule.name = name;
        rule.category = category;
        rule.description = description;
        rule.birth = maskFromDigits(birth);
        rule.survival = maskFromDigits(survival);
        rule.suggested = start;
        presets.push_back(rule);
    };

    add("Classic", "Conway's Game of Life", "3", "23", random(30),
        "The original. Gliders, blinkers and still lifes settle out of the chaos.");
    add("Classic", "HighLife", "36", "23", random(30),
        "Life with one extra birth rule, enough to allow a pattern that copies itself.");
    add("Classic", "Life 34", "34", "34", random(12),
        "An explosive cousin of Life. Small patterns blow up into seething chaos.");
    add("Classic", "Pseudo Life", "357", "238", random(30),
        "Looks like Life at a glance, then evolves in its own direction.");
    add("Classic", "Inverse Life", "0123478", "34678", random(70),
        "Life with alive and dead swapped: dark gliders crossing a bright field.");

    add("Chaotic", "Seeds", "2", "", cluster,
        "Every cell dies after one step, yet a few cells explode outward forever.");
    add("Chaotic", "Serviettes", "234", "", cluster,
        "Nothing survives a step, but the births weave patterns like a Persian rug.");
    add("Chaotic", "Live Free or Die", "2", "0", cluster,
        "Only lonely cells survive. Everything else erupts into fast-moving chaos.");
    add("Chaotic", "Long Life", "345", "5", random(30),
        "Mostly quiet, with the odd oscillator that takes a very long time to repeat.");
    add("Chaotic", "Gnarl", "1", "1", seed,
        "A single cell grows into a gnarled, endlessly expanding tangle.");

    add("Fractal", "Replicator", "1357", "1357", seed,
        "Every pattern keeps making copies of itself. Start from a single cell.");
    add("Fractal", "Fredkin", "1357", "02468", seed,
        "A parity rule: whatever you draw is replicated in every direction.");

    add("Growth", "Life without Death", "3", "012345678", random(4),
        "Cells never die. Crystals and ladders creep outward until they collide.");
    add("Growth", "Coral", "3", "45678", random(38),
        "Slow, branching growth with the texture of coral.");
    add("Growth", "Land Rush", "35", "234578", random(8),
        "Territory spreads quickly from a few settlers and fills every gap.");
    add("Growth", "Bugs", "3567", "15678", random(25),
        "Noisy blobs that crawl about and merge like colonies of insects.");
    add("Growth", "Bacteria", "34", "456", random(25),
        "Colonies with busy interiors that push steadily outward.");

    add("Organic", "Diamoeba", "35678", "5678", random(50),
        "Diamond-shaped amoebas that swell and shrink unpredictably.");
    add("Organic", "Amoeba", "357", "1358", random(25),
        "Shifting blobs with a restless, chaotic interior.");
    add("Organic", "Holstein", "35678", "4678", random(50),
        "Patches of alive and dead drift like the markings on a Holstein cow.");
    add("Organic", "Vote", "5678", "45678", random(50),
        "Majority rules. Noise smooths out into calm, rounded regions.");

    add("Structured", "Day & Night", "3678", "34678", random(50),
        "Perfectly symmetric: alive and dead cells behave exactly the same way.");
    add("Structured", "Anneal", "4678", "35678", random(50),
        "A twist on majority vote. Blobs slowly anneal as their borders shrink.");
    add("Structured", "Maze", "3", "12345", random(6),
        "Sparse cells grow into winding maze corridors.");
    add("Structured", "Mazectric", "3", "1234", random(6),
        "Like Maze, with longer and straighter corridors.");
    add("Structured", "Gems", "3457", "4568", random(18),
        "Faceted crystals that grow slowly, like gemstones.");
    add("Structured", "Stains", "3678", "235678", random(12),
        "Blotches spread a little, then set into permanent stains.");
    add("Structured", "Walled Cities", "45678", "2345", random(20),
        "Busy city centres sealed inside solid walls.");

    add("Other", "Morley (Move)", "368", "245", random(50),
        "Rich in gliders and slow, smoky puffers.");
    add("Other", "2x2", "36", "125", random(30),
        "Patterns made of 2\xC3\x97" "2 blocks stay made of 2\xC3\x97" "2 blocks forever.");
    add("Other", "Coagulations", "378", "235678", random(12),
        "Scattered cells clot together into one spreading mass.");
    add("Other", "Assimilation", "345", "4567", random(15),
        "Diamonds expand steadily and absorb everything they touch.");

    return presets;
}

} // namespace

const std::vector<Rule>& presetRules()
{
    static const std::vector<Rule> presets = buildPresets();
    return presets;
}

int findPreset(std::uint16_t birth, std::uint16_t survival)
{
    const std::vector<Rule>& presets = presetRules();
    for (int i = 0; i < static_cast<int>(presets.size()); ++i)
        if (presets[i].birth == birth && presets[i].survival == survival) return i;
    return -1;
}
