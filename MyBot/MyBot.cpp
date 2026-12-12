#define _CRT_SECURE_NO_WARNINGS
#include "MyBot.h"
#include <dpp/dpp.h>
#include <cstdlib>
#include <iostream>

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
		if (dpp::run_once<struct register_bot_commands>()) {
			std::vector<dpp::slashcommand> commands{
				{ "ping", "Ping pong!", bot.me.id },
				{ "hi", "Say hi to the bot!", bot.me.id }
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
		co_return;
		});

	bot.start(dpp::st_wait);
	return 0;
}