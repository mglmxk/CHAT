#pragma once
#include "ichat_store.hpp"
#include "message_factory.hpp"
#include "metrics.hpp"
#include "server_config.hpp"
#include "ports/presenter.hpp"
#include "ports/event_publisher.hpp"
#include "ports/clock.hpp"
#include "ports/archiver.hpp"
#include "event_serializer.hpp"
#include "command_registry.hpp"
#include <string>
#include <vector>
#include <future>
#include <utility>
#include <chrono>

class CommandCatalog {
public:
    CommandCatalog(IChatStore& store, MessageFactory& factory, IPresenter& ui,
                   IEventPublisher& events, IClock& clock, IArchiver& archiver,
                   Metrics* metrics = nullptr, ConfigStore* config = nullptr)
        : store_(store), factory_(factory), ui_(ui),
          events_(events), clock_(clock), archiver_(archiver),
          metrics_(metrics), config_(config) {}

    void install(CommandRegistry& reg) {
        reg.register_command("/join", [this](RoomName r) {
            if (!store_.room_exists(r.str())) store_.create_room(r.str());
            if (metrics_) metrics_->connection_opened();
            events_.publish(to_envelope(UserJoined{r.str(), nick_, to_ms(clock_.now())}));
            ui_.success("Комната '" + r.str() + "' создана, вы вошли");
        });
        reg.register_command("/leave", [this](RoomName r) {
            if (!store_.room_exists(r.str())) throw UnknownRoomError(r.str());
            if (metrics_) metrics_->connection_closed();
            events_.publish(to_envelope(UserLeft{r.str(), nick_, to_ms(clock_.now())}));
            ui_.warn("Вы покинули '" + r.str() + "'");
        });
        reg.register_command("/msg", [this](RoomName r, std::string text) {
            auto m = factory_.text(nick_, text);
            MessagePosted ev{r.str(), m.author(), m.render(), m.id().sequence(), to_ms(m.id().timestamp())};
            store_.post(r.str(), std::move(m));
            events_.publish(to_envelope(ev));
            ui_.success("Отправлено в '" + r.str() + "'");
        });
        reg.register_command("/topic", [this](RoomName r, std::string topic) {
            store_.post(r.str(), factory_.system("Тема: " + topic));
            ui_.success("Тема '" + r.str() + "' изменена");
        });
        reg.register_command("/react", [this](RoomName r, size_t i, std::string emoji) {
            store_.react(r.str(), i, emoji);
            ui_.success("Реакция " + emoji + " добавлена");
        });
        reg.register_command("/history", [this](RoomName r) {
            ui_.history(r.str(), store_.history(r.str(), HistoryQuery{}));
        });
        reg.register_command("/history-by", [this](RoomName r, std::string author) {
            ui_.history(r.str(), store_.history(r.str(), HistoryQuery{author, 0}));
        });
        reg.register_command("/archive", [this](RoomName r, std::string path) {
            auto fut = archiver_.archive(r.str(), path);
            pending_archives_.emplace_back(r.str(), std::move(fut));
            ui_.success("Архивация '" + r.str() + "' начата -> " + path);
        });
        reg.register_command("/stats", [this]() {
            if (!metrics_) { ui_.info("Метрики недоступны"); return; }
            ui_.info("Доставлено сообщений: " + std::to_string(metrics_->delivered()));
            ui_.info("Активных соединений: " + std::to_string(metrics_->connections()));
            ui_.info("Создано комнат: " + std::to_string(metrics_->rooms()));
            ui_.info("Отключено по таймауту: " + std::to_string(metrics_->reaped()));
        });
        reg.register_command("/config-set", [this](std::string key, std::string value) {
            if (!config_) { ui_.error("Конфигурация недоступна"); return; }
            auto cfg = std::make_unique<ServerConfig>(*config_->load());  
            if (key == "max_message_size") cfg->max_message_size = std::stoull(value);
            else if (key == "inactivity_timeout_ms") cfg->inactivity_timeout_ms = std::stoi(value);
            else if (key == "room_limit") cfg->room_limit = std::stoull(value);
            else { ui_.error("Неизвестный параметр: " + key); return; }
            cfg->generation++;
            config_->publish(std::move(cfg));   
            ui_.success("Конфигурация обновлена: " + key + " = " + value);
        });
        reg.register_command("/config-show", [this]() {
            if (!config_) { ui_.info("Конфигурация недоступна"); return; }
            const ServerConfig* c = config_->load();   
            ui_.info("max_message_size = " + std::to_string(c->max_message_size));
            ui_.info("inactivity_timeout_ms = " + std::to_string(c->inactivity_timeout_ms));
            ui_.info("room_limit = " + std::to_string(c->room_limit));
        });
        reg.register_command("/rooms", [this]() { ui_.room_list(store_.room_names()); });
        reg.register_command("/who",   [this]() { ui_.room_list(store_.room_names()); });
        reg.register_command("/nick",  [this](std::string n) {
            nick_ = n;
            ui_.success("Ник изменён на " + n);
        });
        reg.register_command("/kick", [this](RoomName r, std::string n) {
            events_.publish(to_envelope(UserLeft{r.str(), n, to_ms(clock_.now())}));
            ui_.warn(n + " выгнан из " + r.str());
        });
    }

    void poll_archive_results() {
        for (auto it = pending_archives_.begin(); it != pending_archives_.end();) {
            if (it->second.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
                try {
                    size_t n = it->second.get();
                    ui_.success("Архив '" + it->first + "' готов: " + std::to_string(n) + " сообщений");
                } catch (const std::exception& e) {
                    ui_.error(std::string("Ошибка архивации: ") + e.what());
                }
                it = pending_archives_.erase(it);
            } else {
                ++it;
            }
        }
    }

private:
    IChatStore& store_;
    MessageFactory& factory_;
    IPresenter& ui_;
    IEventPublisher& events_;
    IClock& clock_;
    IArchiver& archiver_;
    Metrics* metrics_ = nullptr;
    ConfigStore* config_ = nullptr;
    std::string nick_ = "Никита";
    std::vector<std::pair<std::string, std::future<size_t>>> pending_archives_;
};