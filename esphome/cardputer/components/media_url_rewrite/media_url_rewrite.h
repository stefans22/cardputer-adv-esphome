#pragma once
#include "esphome/components/api/api_server.h"
#include "esphome/components/media_player/media_player.h"
#include "esphome/core/component.h"
#include "esphome/core/log.h"
#include "url_rewrite.h"

namespace esphome::media_url_rewrite {

// Visible media player in front of an internal one (target). Forwards every command and, if enabled, rewrites
// stream URLs to the IP Home Assistant connects from. Reason: HA hands ESPHome players its configured local URL,
// which may be unreachable from the device's network (ADR 0007). The speaker media player is `final`, hence a
// front player instead of a subclass.
class RewritingMediaPlayer : public media_player::MediaPlayer, public Component {
 public:
  explicit RewritingMediaPlayer(media_player::MediaPlayer *target) : target_(target) {}
  void set_rewrite(bool enabled, uint16_t port) {
    this->enabled_ = enabled;
    this->port_ = port;
  }

  void setup() override {
    this->target_->add_on_state_callback([this](media_player::MediaPlayerState) { this->mirror_(); });
    this->mirror_();  // without an initial state HA shows the player as unavailable
  }
  // Set up after the internal player so its state is ready
  float get_setup_priority() const override { return setup_priority::PROCESSOR - 1.0f; }

  media_player::MediaPlayerTraits get_traits() override { return this->target_->get_traits(); }
  bool is_muted() const override { return this->target_->is_muted(); }

 protected:
  void control(const media_player::MediaPlayerCall &call) override {
    auto fwd = this->target_->make_call();
    if (call.get_command().has_value()) fwd.set_command(*call.get_command());
    if (call.get_volume().has_value()) fwd.set_volume(*call.get_volume());
    if (call.get_announcement().has_value()) fwd.set_announcement(*call.get_announcement());
    if (call.get_media_url().has_value()) {
      const std::string &url = *call.get_media_url();
      std::string out = this->enabled_ ? ::url_rewrite::rewrite_url(url, this->ha_peer_(), this->port_) : url;
      // log without the query part, it holds tokens
      ESP_LOGI("media_url_rewrite", "URL %s -> %s", url.substr(0, url.find('?')).c_str(),
               out == url ? "(unchanged)" : out.substr(0, out.find('?')).c_str());
      fwd.set_media_url(out);
    }
    fwd.perform();
  }

  void mirror_() {
    this->state = this->target_->state;
    this->volume = this->target_->volume;
    this->publish_state();
  }

  std::string ha_peer_() {
    if (api::global_api_server == nullptr) return "";
    for (const auto &client : api::global_api_server->active_clients()) {
      if (!client->is_authenticated()) continue;
      char buf[socket::SOCKADDR_STR_LEN];
      return client->get_peername_to(buf);
    }
    return "";
  }

  media_player::MediaPlayer *target_;
  bool enabled_{true};
  uint16_t port_{8123};
};

}  // namespace esphome::media_url_rewrite
