#define _CRT_SECURE_NO_WARNINGS
#include "MyBot.h"
#include <dpp/dpp.h>
#include <cstdlib>
#include <iostream>
#include <random>
#include "TagStore.h"


/* Invite the bot with the scopes 'bot' and 'applications.commands'. */
// A small helper to read a string option out of a subcommand by its NAME.
// "static" here means this function is private to this .cpp file.
static std::string get_str(const dpp::command_data_option& sub, const std::string& key) {
	for (const auto& o : sub.options) {
		if (o.name == key) {
			// o.value is a std::variant (it can hold a string, a number, an ID...).
			// get_if<T> checks "does it hold a T?" and gives back a POINTER if yes,
			// or nullptr if no. That makes it safe, unlike std::get which throws.
			if (auto s = std::get_if<std::string>(&o.value)) return *s;   // *s = read through the pointer
		}
	}
	return {};   // empty string if the option wasn't found
}

// Takes the event and the store and RETURNS the reply text.
// It doesn't send anything itself, so the logic stays separate from Discord I/O.
// "TagStore& store" is a reference (no copy) and NOT const, because add/remove
// change the store.
std::string handle_tag(const dpp::slashcommand_t& event, TagStore& store) {
	const dpp::snowflake guild = event.command.guild_id;

	// In a DM there's no server, so the ID is 0. static_cast converts the ID
	// to a plain 64-bit number so we can compare it with 0.
	if (static_cast<uint64_t>(guild) == 0) return "Tags only work inside a server.";

	// Slash command data is nested: the command contains a subcommand, which
	// contains its options. options[0] is the subcommand the user chose.
	const dpp::command_interaction cmd = event.command.get_command_interaction();
	const dpp::command_data_option& sub = cmd.options[0];

	const std::string name = get_str(sub, "name");   // empty for "list"

	if (sub.name == "add") {
		// Switching on an enum works (unlike on strings), and compilers can warn
		// if you forget one of the cases.
		switch (store.add(guild, name, get_str(sub, "text"))) {
		case TagStore::AddResult::Added:         return "Tag `" + name + "` created.";
		case TagStore::AddResult::AlreadyExists: return "That tag already exists.";
		case TagStore::AddResult::InvalidName:   return "Names must be 1-32 characters.";
		case TagStore::AddResult::TextTooLong:   return "Text must be 1-2000 characters.";
		}
	}
	else if (sub.name == "get") {
		auto text = store.get(guild, name);        // std::optional<std::string>
		// An optional is "true" if it holds a value. *text reads the value inside.
		return text ? *text : "No tag called `" + name + "`.";
	}
	else if (sub.name == "remove") {
		return store.remove(guild, name) ? "Removed `" + name + "`."
			: "No tag called `" + name + "`.";
	}
	else if (sub.name == "list") {
		auto names = store.list(guild);
		if (names.empty()) return "No tags yet. Try `/tag add`.";

		std::string out = "Tags: ";
		for (size_t i = 0; i < names.size(); ++i) {
			// Put a comma before every name except the first (i is 0 for the first).
			out += (i ? ", " : "") + names[i];
		}
		return out;
	}
	return "Unknown subcommand.";   // fallback so every path returns something
}
int main()
{
	TagStore tags;

	
	const char* token = std::getenv("BOT_TOKEN");
	if (!token) {
		std::cerr << "BOT_TOKEN is not set\n";
		return 1;
	}

	/* Create bot cluster */
	dpp::cluster bot(token);

	/* Output simple log messages to stdout */
	bot.on_log(dpp::utility::cout_logger());

	// [&tags] is a "capture": the lambda gets a reference to the tags variable.
	// It's safe here only because 'tags' lives as long as main() does.
	bot.on_slashcommand([&tags](const dpp::slashcommand_t& event) -> dpp::task<void> {
		const std::string name = event.command.get_command_name();
		if (name == "tag") {
			co_await event.co_reply(handle_tag(event, tags));
		}
		co_return;
		});

	/* Register slash commands in on_ready */
	bot.on_ready([&bot](const dpp::ready_t& event) {
		dpp::slashcommand avatar("avatar", "Show a user's avatar", bot.me.id);
		dpp::slashcommand roll("roll", "Roll a dice", bot.me.id);
		dpp::slashcommand tag("tag", "Manage server tags", bot.me.id);

		if (dpp::run_once<struct register_bot_commands>()) {
			std::vector<dpp::slashcommand> commands{
				{ "ping", "Ping pong!", bot.me.id },
				{ "hi", "Say hi to the bot!", bot.me.id },
				avatar.add_option(dpp::command_option(dpp::co_user, "user", "Whose avatar", true)),
				roll.add_option(dpp::command_option(dpp::co_integer, "die", "Number of sides", true)
				.set_min_value(2)
				.set_max_value(1000)),
				tag.add_option(dpp::command_option(dpp::co_sub_command, "add", "Create a tag")
				   .add_option(dpp::command_option(dpp::co_string, "name", "Tag name", true))),

				tag.add_option(dpp::command_option(dpp::co_sub_command, "get", "Show a tag")
					.add_option(dpp::command_option(dpp::co_string, "name", "Tag name", true))),

				tag.add_option(dpp::command_option(dpp::co_sub_command, "remove", "Remove a Tag")
					.add_option(dpp::command_option(dpp::co_string, "name", "Tag name", true))),

				tag.add_option(dpp::command_option(dpp::co_sub_command, "list", "List all tags"))
			};

			bot.global_bulk_command_create(commands);
		}
		});

	/* Handle slash commands (coroutine handler) */
	bot.on_slashcommand([](const dpp::slashcommand_t& event) -> dpp::task<void> {
		const std::string name = event.command.get_command_name();


		if (name == "ping") {
			co_await event.co_reply("Pong!");
		}
		else if (name == "hi") {
			co_await event.co_reply("Hello! How are you?");
		}
		else if (name == "avatar") {
			dpp::snowflake id = std::get<dpp::snowflake>(event.get_parameter("user"));
			const dpp::user& u = event.command.get_resolved_user(id);

			dpp::embed e = dpp::embed()
				.set_title(u.username + "'s avatar")
				.set_image(u.get_avatar_url(1024));
			co_await event.co_reply(dpp::message().add_embed(e));
		}
		else if (name == "roll") {
			int64_t sides = std::get<int64_t>(event.get_parameter("die"));
			thread_local std::mt19937_64 rng{ std::random_device{}() };
			std::uniform_int_distribution<int64_t> dist(1, sides);

			int64_t result = dist(rng);

			co_await event.co_reply("You rolled a " + std::to_string(result));
		}
		co_return;
		});

	bot.start(dpp::st_wait);
	return 0;
}