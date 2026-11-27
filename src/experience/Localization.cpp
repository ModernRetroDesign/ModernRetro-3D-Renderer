// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Localization.hpp>
#include "UiJson.hpp"
#include "UiCatalogs.hpp"
namespace mrr::ui {
using detail::need;
std::set<std::string> placeholders(std::string_view value) {
    std::set<std::string> fields;
    for(std::size_t i=0;i<value.size();++i) {
        if(value[i]=='}')need(false,"unmatched translation brace");
        if(value[i]!='{')continue;
        const auto end=value.find('}',i+1);need(end!=value.npos,"unmatched translation brace");
        const auto key=value.substr(i+1,end-i-1);need(detail::key(key),"invalid translation placeholder");
        fields.emplace(key);i=end;
    }return fields;
}
Catalog parseCatalog(std::string_view bytes) {
    const auto j=detail::parse(bytes,256*1024);
    need(j.is_object()&&j.size()==5&&j.at("format")=="mrr-ui-catalog"&&j.at("version")==1,"unsupported catalog");
    Catalog out{j.at("locale").get<std::string>(),j.at("review").get<std::string>(),{}};
    need(out.locale=="en"||out.locale=="es","unsupported locale");
    need(out.review=="authoritative"||out.review=="provisional-unreviewed"||out.review=="human-reviewed","invalid review classification");
    const auto& rows=j.at("strings");need(rows.is_array()&&rows.size()<=512,"catalog entry bound");
    for(const auto& row:rows) {
        need(row.is_object()&&row.size()==2,"invalid catalog row");
        const auto key=row.at("key").get<std::string>(),value=row.at("value").get<std::string>();
        need(detail::key(key)&&!value.empty()&&value.size()<=4096,"invalid translation key or value");
        need(value.find('\0')==value.npos,"null translation text");
        static_cast<void>(placeholders(value));need(out.strings.emplace(key,value).second,"duplicate translation key");
    }
    need(!out.strings.empty(),"empty catalog");return out;
}
void validateTranslation(const Catalog& english,const Catalog& translation) {
    need(english.locale=="en","English fallback required");
    for(const auto& [key,value]:translation.strings) {
        const auto it=english.strings.find(key);need(it!=english.strings.end(),"translation key absent from baseline");
        need(placeholders(it->second)==placeholders(value),"translation placeholder mismatch");
    }
}
Localization::Localization(Catalog english) {
    need(english.locale=="en"&&!english.strings.empty(),"English baseline required");
    catalogs_.emplace("en",std::move(english));
}
void Localization::add(Catalog catalog) {
    need(catalog.locale!="en","cannot replace authoritative baseline");
    validateTranslation(catalogs_.at("en"),catalog);
    const auto locale=catalog.locale;
    catalogs_.insert_or_assign(locale,std::move(catalog));
}
void Localization::language(std::string_view language) {
    need(catalogs_.contains(language),"language catalog unavailable");locale_=language;
}
const std::string& Localization::language()const noexcept{return locale_;}
const Catalog& Localization::current()const{return catalogs_.at(locale_);}
const std::set<std::string>& Localization::missing()const noexcept{return missing_;}
std::string Localization::text(std::string_view key,const std::map<std::string,std::string,std::less<>>& args) {
    need(detail::key(key),"invalid requested translation key");
    auto found=current().strings.find(key);
    const std::string* value=nullptr;
    if(found!=current().strings.end())value=&found->second;
    else {
        if(missing_.size()<64)missing_.emplace(key);
        const auto fallback=catalogs_.at("en").strings.find(key);
        need(fallback!=catalogs_.at("en").strings.end(),"translation key missing from English");value=&fallback->second;
    }
    const auto fields=placeholders(*value);need(fields.size()==args.size(),"formatted message argument mismatch");
    for(const auto& [argumentName,arg]:args) {
        need(fields.contains(argumentName)&&arg.size()<=4096,"invalid message argument");
        static_cast<void>(nlohmann::json(arg).dump());
    }
    std::string out;out.reserve(value->size());
    for(std::size_t i=0;i<value->size();++i) {
        if((*value)[i]!='{'){out+=(*value)[i];continue;}
        const auto end=value->find('}',i+1);out+=args.at(value->substr(i+1,end-i-1));i=end;
    }
    need(out.size()<=16384,"formatted message size bound");return out;
}
std::string Localization::plural(std::string_view key,unsigned count) {
    return text(std::string(key)+(count==1?".one":".other"),{{"count",std::to_string(count)}});
}
Localization bundledLocalization() {
    Localization out(parseCatalog(embedded::english));out.add(parseCatalog(embedded::spanish));return out;
}
}
