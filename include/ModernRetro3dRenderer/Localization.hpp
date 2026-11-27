// SPDX-License-Identifier: MIT
#pragma once
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace mrr::ui {
struct Catalog {
    std::string locale, review;
    std::map<std::string,std::string,std::less<>> strings;
};
Catalog parseCatalog(std::string_view);
void validateTranslation(const Catalog& english,const Catalog& translation);
std::set<std::string> placeholders(std::string_view);
class Localization {
public:
    explicit Localization(Catalog english);
    void add(Catalog); // Validates placeholders before changing current resources.
    void language(std::string_view); // Known locales only; leaves old locale on error.
    const std::string& language() const noexcept;
    std::string text(std::string_view,const std::map<std::string,std::string,std::less<>>& args={});
    std::string plural(std::string_view,unsigned count);
    const std::set<std::string>& missing() const noexcept;
    const Catalog& current() const;
private:
    std::map<std::string,Catalog,std::less<>> catalogs_;
    std::string locale_="en";
    std::set<std::string> missing_;
};
Localization bundledLocalization(); // Embedded, pinned project-owned English + provisional Spanish.
}
