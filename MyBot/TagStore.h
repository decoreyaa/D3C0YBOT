// Without this, including the header twice in one project would define
// the class twice and cause errors. It means "only include me once."
#pragma once

#include <dpp/dpp.h>
#include <algorithm>      // std::transform, std::sort
#include <cctype>         // std::tolower
#include <mutex>          // std::mutex, std::lock_guard
#include <optional>       // std::optional
#include <string>
#include <unordered_map>  // hash map: fast lookup by key
#include <vector>

// A class bundles data (the tags) with the functions that work on that data.
// Nothing in it knows about Discord commands, only about storing tags.
class TagStore {
public:   // everything below is usable by outside code

    // "enum class" is a set of named options. Using one instead of returning
    // a number or string means the compiler can check you handled every case.
    enum class AddResult { Added, AlreadyExists, InvalidName, TextTooLong };

    // Parameters explained:
    //   dpp::snowflake  -> a Discord ID (server, user, etc.), passed by value (it's small)
    //   const std::string& -> a REFERENCE to a string: no copy is made, and "const"
    //                         promises this function won't change it
    AddResult add(dpp::snowflake guild, const std::string& raw_name, const std::string& text) {
        // Lowercase the name so "Rules" and "rules" are the same tag.
        const std::string name = normalize(raw_name);

        // Validate BEFORE touching the data. Return early on bad input.
        if (name.empty() || name.size() > 32) return AddResult::InvalidName;
        if (text.empty() || text.size() > 2000) return AddResult::TextTooLong;

        // lock_guard locks the mutex right here, and unlocks it automatically
        // when the function ends (even if an error is thrown). This pattern,
        // "acquire in the constructor, release in the destructor", is called RAII.
        // The lock stops two threads from changing the map at the same time.
        std::lock_guard<std::mutex> lock(mutex_);

        // tags_[guild] finds this server's inner map, creating an empty one if needed.
        // try_emplace adds the tag ONLY if the name isn't already there.
        // It returns a pair: (iterator to the entry, true if it was newly added).
        // "auto [it, inserted]" is a structured binding that unpacks that pair.
        auto [it, inserted] = tags_[guild].try_emplace(name, text);

        // Condition ? a : b is shorthand for if/else that produces a value.
        return inserted ? AddResult::Added : AddResult::AlreadyExists;
    }

    // std::optional<T> either holds a T or holds nothing. It's a safe way to say
    // "this might not exist" without a magic value like "" or -1.
    // The trailing "const" promises this function doesn't modify the TagStore.
    std::optional<std::string> get(dpp::snowflake guild, const std::string& raw_name) const {
        std::lock_guard<std::mutex> lock(mutex_);

        // .find() returns an ITERATOR: a pointer-like handle to the entry,
        // or .end() if the key wasn't found. We use find instead of tags_[guild]
        // because operator[] would silently CREATE an empty entry for a missing key.
        auto g = tags_.find(guild);
        if (g == tags_.end()) return std::nullopt;   // nullopt = "no value"

        // For a map iterator, ->first is the key and ->second is the value.
        auto t = g->second.find(normalize(raw_name));
        if (t == g->second.end()) return std::nullopt;

        return t->second;   // automatically wrapped into an optional holding the text
    }

    bool remove(dpp::snowflake guild, const std::string& raw_name) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto g = tags_.find(guild);
        if (g == tags_.end()) return false;

        // erase(key) returns how many entries it removed (0 or 1 here),
        // so "> 0" turns that into true/false: "did anything get removed?"
        return g->second.erase(normalize(raw_name)) > 0;
    }

    std::vector<std::string> list(dpp::snowflake guild) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<std::string> names;   // a resizable array

        auto g = tags_.find(guild);
        if (g != tags_.end()) {
            // Range-based for loop with a structured binding: each map entry is a
            // (name, text) pair. "const auto&" avoids copying each entry.
            // We only need the name, so the text is unused.
            for (const auto& [name, text] : g->second) names.push_back(name);
        }

        // unordered_map has no defined order, so sort for a stable, readable list.
        std::sort(names.begin(), names.end());
        return names;   // returned by value; the compiler moves it, no slow copy
    }

    // TODO: save(const std::string& path) / load(const std::string& path) -> JSON
    // TODO: store an owner ID with each tag (replace the std::string value with a struct)

private:   // only code inside this class can touch these

    // static = doesn't need a TagStore object; it uses no member data.
    // Note the parameter is taken BY VALUE (a copy) on purpose: we want our own
    // copy to modify, and we return it.
    static std::string normalize(std::string s) {
        // std::transform runs a function on every character, writing results to
        // the output range (here, back into s itself).
        // The part in [] is a LAMBDA: an inline, unnamed function.
        // tolower needs an "unsigned char" to be safe, then we cast back to char.
        std::transform(s.begin(), s.end(), s.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    // "mutable" lets this member be locked even inside const functions
    // (get and list). Locking changes the mutex's internal state, but doesn't
    // change the tags, so it's considered fine.
    mutable std::mutex mutex_;

    // Outer map: server ID -> that server's tags.
    // Inner map: tag name -> tag text.
    // The trailing underscore on member names is a common convention that
    // makes member variables easy to tell apart from parameters.
    std::unordered_map<dpp::snowflake,
        std::unordered_map<std::string, std::string>> tags_;
};