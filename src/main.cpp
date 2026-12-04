
#include <regex>
#include <set>
#include <fstream>
#include <iostream>
#include "time.h"
#include "items.h"
#include "mqtt.h"
void event_loop();
int main(int argc, char **argv)
{
    std::string cfg_path = argc > 1 ? std::string(argv[1]) : "config.json";
    std::ifstream cfg(cfg_path);
    if (cfg.fail()) {
        log("config", "file not found", LOG_ERROR);
        exit(1);
    }
    auto j = json::parse(cfg);
    init_mqtt(j["MQTT"]);

    init_items(j);

    event_loop();

    exit_mqtt();
    return 0;
}
bool running = true;
std::set<std::shared_ptr<timer>> timer_queue;
std::set<std::shared_ptr<timer>> remove_timer_queue;
std::shared_ptr<timer> set_timer(std::function<void()> action, int64_t delay)
{
    auto t = std::make_shared<timer>(timer({get_milliseconds()+delay, action}));
    timer_queue.insert(t);
    return t;
}
void clear_timer(std::shared_ptr<timer> timer)
{
    remove_timer_queue.insert(timer);
}
int64_t last_item_update;
void event_loop()
{
    while (running) {
		int64_t now = get_milliseconds();
        int64_t wait_time = 1000;
        for (auto &t : remove_timer_queue) {
            timer_queue.erase(t);
        }
        remove_timer_queue.clear();
        for (auto it=timer_queue.begin(); it!=timer_queue.end(); ) {
            if ((*it)->time <= now) {
                (*it)->action();
                it = timer_queue.erase(it);
            } else {
                wait_time = std::min((*it)->time - now, wait_time);
                ++it;
            }
        }
        if (now - last_item_update > 500) {
            loop_items();
            last_item_update = now;
        }
		loop_mqtt(wait_time);
	};
}
