#include "units.h"
#include "layout.h"
#include "conv_table.h"
#include <algorithm>

namespace calc32 {

// Sorted by name, the first one is chosen
static Units::List sorted(std::vector<std::pair<std::string, int>> items)
{
    std::sort(items.begin(), items.end());
    Units::List list;
    for (const auto &i : items) { list.names.push_back(i.first); list.ids.push_back(i.second); }
    return list;
}

void Units::fill(bool russian)
{
    m_russian = russian;
    std::vector<std::pair<std::string, int>> items;
    for (unsigned i = 0; i < conv_table_len; i++) items.push_back({ resourceText(int(conv_table[i].category), russian), int(i) });
    m_lists[Category] = sorted(items);
    fillUnits();
}

void Units::fillUnits()
{
    const conv_t *units = conv_table[chosen(Category)].items;
    std::vector<std::pair<std::string, int>> items;
    for (int i = 0; units[i].unit; i++) items.push_back({ resourceText(int(units[i].unit), m_russian), i });
    m_lists[From] = m_lists[To] = sorted(items);
}

void Units::choose(int list, int index)
{
    if (index < 0 || index >= int(m_lists[list].ids.size())) return;
    m_lists[list].current = index;
    if (list == Category) fillUnits();
}

void Units::translate(bool russian)
{
    if (m_lists[Category].ids.empty()) { fill(russian); return; }
    const int ids[Count] = { chosen(Category), chosen(From), chosen(To) };      // another language has another order
    fill(russian);
    for (int n = 0; n < Count; n++) {                                           // the category first: it fills the other two
        const std::vector<int> &all = m_lists[n].ids;
        choose(n, int(std::find(all.begin(), all.end(), ids[n]) - all.begin()));
    }
}

} // namespace calc32
