/* Prints what the bot would answer, without connecting to Discord:

     preview_commands setlistmodules event=MM2017
       What the command posts with these parameters. Only of commands with a
       render_post(), which are those whose pinned posts are kept up to date.
     preview_commands module popipo
       What the command suggests after typing this into its first option

   Like the bot, it opens the port for the metrics, so it can't run beside one. */
import std;
import bot;
import commands;
import dpp;
import temp_dir;

namespace
{
    void
    print_component(const dpp::component& component)
    {
        if (!component.content.empty()) {
            std::println("{}", component.content);
        }
        if (component.accessory && component.accessory->type == dpp::cot_thumbnail) {
            std::println("[thumbnail]");
        }
        for (const auto& child : component.components) {
            print_component(child);
        }
    }

    int
    print_post(iface_command& command, std::span<char* const> args)
    {
        post_parameters parameters;
        for (const std::string_view arg : args) {
            const auto equals = arg.find('=');
            if (equals == arg.npos) {
                std::println(std::cerr, "Not name=value: {}", arg);
                return 2;
            }
            parameters[std::string{arg.substr(0, equals)}] = arg.substr(equals + 1);
        }
        const auto messages = command.render_post(parameters, std::numeric_limits<std::size_t>::max());
        if (messages.empty()) {
            std::println(std::cerr, "It has nothing to post for that, or no render_post()");
            return 1;
        }
        for (const auto& [i, message] : std::views::enumerate(messages)) {
            std::println("--- Message {} of {}", i + 1, messages.size());
            for (const auto& component : message.components) {
                print_component(component);
            }
        }
        return 0;
    }

    int
    print_suggestions(iface_command& command, std::string typed)
    {
        dpp::command_option option;
        option.type = dpp::co_string;
        option.focused = true;
        option.value = std::move(typed);
        dpp::autocomplete_t event;
        event.options.push_back(std::move(option));
        const auto response = command.on_autocomplete(event);
        if (!response) {
            std::println(std::cerr, "No suggestions: {}", response.error().message());
            return 1;
        }
        for (const auto& choice : response->autocomplete_choices) {
            const auto* value = std::get_if<std::string>(&choice.value);
            std::println("{}  [{}]", choice.name, value ? *value : "");
        }
        return 0;
    }
}

int
main(int argc, char** argv)
{
    const std::span args{argv, static_cast<std::size_t>(argc)};
    if (args.size() < 3) {
        std::println(std::cerr, "usage: {0} <command> <name>=<value>...\n       {0} <command> <typed text>", args[0]);
        return 2;
    }
    /* The bot takes its database from these, and this shouldn't touch a real one */
    if (std::getenv("SONGBOT_DATABASE") || std::getenv("CREDENTIALS_DIRECTORY")) {
        std::println(std::cerr, "Unset SONGBOT_DATABASE and CREDENTIALS_DIRECTORY first");
        return 2;
    }

    const temp_dir dir;
    const auto config = dir.path / "config.ini";
    std::ofstream{config} << "[discord]\napi_token = not-a-real-token\nowner_id = 39\n";
    context ctx(config.string(), {"preview", ""});
    ctx.commands = make_commands(ctx);

    const auto command = ctx.commands.find(std::string_view{args[1]});
    if (command == ctx.commands.end()) {
        std::println(std::cerr, "There is no /{}", args[1]);
        return 2;
    }
    if (std::string_view{args[2]}.contains('=')) {
        return print_post(*command->second, args.subspan(2));
    }
    return print_suggestions(*command->second, args[2]);
}
