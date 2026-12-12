#define _CRT_SECURE_NO_WARNINGS
#include "MyBot.h"
#include <dpp/dpp.h>
#include <cstdlib>
#include <iostream>
#include <random>


/* Invite the bot with the scopes 'bot' and 'applications.commands'. */

int main()
{
	const char* token = std::getenv("BOT_TOKEN");
	if (!token) {
		std::cerr << "BOT_TOKEN is not set\n";
		return 1;
	}

	/* Create bot cluster */
	dpp::cluster bot(token);

	/* Output simple log messages to stdout */
	bot.on_log(dpp::utility::cout_logger());

	/* Register slash commands in on_ready */
	bot.on_ready([&bot](const dpp::ready_t& event) {
		dpp::slashcommand avatar("avatar", "Show a user's avatar", bot.me.id);
		dpp::slashcommand roll("roll", "Roll a dice", bot.me.id);

		if (dpp::run_once<struct register_bot_commands>()) {
			std::vector<dpp::slashcommand> commands{
				{ "ping", "Ping pong!", bot.me.id },
				{ "hi", "Say hi to the bot!", bot.me.id }, 
				avatar.add_option(dpp::command_option(dpp::co_user, "user", "Whose avatar", true)),
				roll.add_option(dpp::command_option(dpp::co_integer, "die", "Number of sides", true)
				.set_min_value(2)
				.set_max_value(1000))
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