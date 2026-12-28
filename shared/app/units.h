// The three lists of the unit conversion mode: the category, from, to
#pragma once
#include "language.h"
#include <string>
#include <vector>

namespace calc32 {

class Units {
public:
    enum { Category, From, To, Count };
    struct List { std::vector<int> ids; std::vector<std::string> names; int current = 0; };     // ids: indices into conv_table

    void fill(const Language &lang);                            // from the beginning
    void translate(const Language &lang);                       // keeps what is chosen
    void choose(int list, int index);                   // a new category fills the other two lists
    const List &list(int n) const { return m_lists[n]; }
    int chosen(int n) const { return m_lists[n].ids[size_t(m_lists[n].current)]; }

private:
    void fillUnits();
    List m_lists[Count];
    const Language *m_lang = nullptr;
};

} // namespace calc32
