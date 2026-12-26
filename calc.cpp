#include <iostream>
#include <string>
#include <vector>
#include "ip_calc.hpp"

constexpr std::uint64_t MAX_SUBNETS = 100000;
const std::string DEFAULT_NETWORK = "192.168.0.0/24";
const std::string DEFAULT_MASK = "26";

struct Options {
    std::string network = DEFAULT_NETWORK;
    std::string mask = DEFAULT_MASK;
    bool help = false;
};

static void print_help() {
    std::cout << "Калькулятор IP-мереж: розбиває IPv4 мережу на підмережі.\n\n"
              << "Використання:\n"
              << "  calc <мережа/CIDR> <нова маска>\n"
              << "  calc --network=<мережа/CIDR> --subnetMask=<нова маска>\n\n"
              << "Параметри:\n"
              << "  --network=<IP/префікс>   Вхідна мережа в CIDR-нотації\n"
              << "                           (за замовчуванням: " << DEFAULT_NETWORK << ")\n"
              << "  --subnetMask=<маска>     Нова маска підмереж: число (26) або формат\n"
              << "                           255.255.255.192 (за замовчуванням: " << DEFAULT_MASK << ")\n"
              << "  --help                   Показати цю довідку\n\n"
              << "Приклади:\n"
              << "  calc 192.168.1.0/28 30\n"
              << "  calc 10.0.0.0/22 255.255.255.0\n"
              << "  calc --network=10.0.0.0/22 --subnetMask=26\n";
}

static bool parse_args(int argc, char *argv[], Options &opt, std::string &error) {
    std::vector<std::string> positional;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            opt.help = true;
        } else if (arg.rfind("--", 0) == 0) {
            std::string name = arg.substr(2);
            std::string value;
            std::size_t eq = name.find('=');
            if (eq != std::string::npos) {
                value = name.substr(eq + 1);
                name = name.substr(0, eq);
            } else if (i + 1 < argc) {
                value = argv[++i];
            } else {
                error = "для параметра --" + name + " не вказано значення";
                return false;
            }
            if (name == "network") {
                opt.network = value;
            } else if (name == "subnetMask") {
                opt.mask = value;
            } else {
                error = "невідомий параметр --" + name;
                return false;
            }
        } else {
            positional.push_back(arg);
        }
    }
    if (positional.size() > 2) {
        error = "забагато аргументів";
        return false;
    }
    if (positional.size() >= 1) {
        opt.network = positional[0];
    }
    if (positional.size() == 2) {
        opt.mask = positional[1];
    }
    return true;
}

// Довжина рядка в символах UTF-8 (щоб коректно вирівнювати кирилицю)
static std::size_t utf8_length(const std::string &s) {
    std::size_t len = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) {
            ++len;
        }
    }
    return len;
}

static std::string pad(const std::string &s, std::size_t width) {
    std::size_t len = utf8_length(s);
    return s + std::string(len < width ? width - len : 1, ' ');
}

int main(int argc, char *argv[]) {
    Options opt;
    std::string error;
    if (!parse_args(argc, argv, opt, error)) {
        std::cerr << "Помилка: " << error << "\n\n";
        print_help();
        return 1;
    }
    if (opt.help) {
        print_help();
        return 0;
    }

    auto net = ipcalc::parse_cidr(opt.network);
    if (!net) {
        std::cerr << "Помилка: некоректна мережа \"" << opt.network
                  << "\", очікується формат 10.0.0.0/22\n";
        return 1;
    }
    auto new_prefix = ipcalc::parse_new_prefix(opt.mask);
    if (!new_prefix) {
        std::cerr << "Помилка: некоректна маска підмереж \"" << opt.mask
                  << "\", очікується число (26) або формат 255.255.255.192\n";
        return 1;
    }
    if (*new_prefix < net->prefix) {
        std::cerr << "Помилка: нова маска /" << *new_prefix
                  << " не може бути меншою за маску мережі /" << net->prefix << "\n";
        return 1;
    }
    if (*new_prefix > 30) {
        std::cerr << "Помилка: підтримуються маски до /30 (у підмережі має бути хоча б 2 хости)\n";
        return 1;
    }

    std::uint64_t count = 1ULL << (*new_prefix - net->prefix);
    if (count > MAX_SUBNETS) {
        std::cerr << "Помилка: забагато підмереж (" << count << "), максимум " << MAX_SUBNETS << "\n";
        return 1;
    }

    std::vector<ipcalc::Subnet> subnets = ipcalc::split(*net, *new_prefix);

    std::cout << "Вхідна мережа: " << ipcalc::to_string(net->address) << "/" << net->prefix << "\n";
    std::cout << "Нова маска підмережі: /" << *new_prefix << "\n";
    std::cout << std::string(35, '-') << "\n";
    std::cout << "Кількість підмереж: " << count << "\n";
    std::cout << "Кількість хостів в одній підмережі: " << ipcalc::hosts_per_subnet(*new_prefix) << "\n";
    std::cout << std::string(35, '-') << "\n";
    std::cout << pad("Підмережа", 21) << pad("Перший Хост", 21) << pad("Останній Хост", 21)
              << "Broadcast\n";
    std::cout << std::string(75, '-') << "\n";
    for (const ipcalc::Subnet &s : subnets) {
        std::cout << pad(ipcalc::to_string(s.network) + "/" + std::to_string(*new_prefix), 21)
                  << pad(ipcalc::to_string(s.first_host), 21)
                  << pad(ipcalc::to_string(s.last_host), 21)
                  << ipcalc::to_string(s.broadcast) << "\n";
    }
    return 0;
}