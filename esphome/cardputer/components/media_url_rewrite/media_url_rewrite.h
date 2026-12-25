#pragma once
#include "esphome/components/api/api_server.h"
#include "esphome/components/media_player/media_player.h"
#include "esphome/components/speaker/speaker.h"
#include "esphome/core/helpers.h"
#include "esphome/core/preferences.h"
#include <vector>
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

  void add_volume_speaker(speaker::Speaker *s) { this->volume_speakers_.push_back(s); }
  void set_blocked(bool blocked) { this->blocked_ = blocked; }  // no playback while Bluetooth needs the memory
  void set_volume_defaults(float initial, float step) {
    this->volume = initial;
    this->volume_step_ = step;
  }

  void setup() override {
    // volume in RTC memory: survives deep sleep, not power loss, and costs no flash writes
    this->volume_pref_ = global_preferences->make_preference<float>(fnv1_hash("cardputer_player_volume"), false);
    float saved;
    if (this->volume_pref_.load(&saved) && saved >= 0.0f && saved <= 1.0f) this->volume = saved;
    this->apply_volume_();
    this->target_->add_on_state_callback([this](media_player::MediaPlayerState) { this->mirror_(); });
    this->mirror_();  // without an initial state HA shows the player as unavailable
  }
  // Set up after the internal player so its state is ready
  float get_setup_priority() const override { return setup_priority::PROCESSOR - 1.0f; }

  media_player::MediaPlayerTraits get_traits() override { return this->target_->get_traits(); }
  bool is_muted() const override { return this->target_->is_muted(); }

 protected:
  void control(const media_player::MediaPlayerCall &call) override {
    // Volume stays here (the internal player would save every change to flash); the rest is forwarded.
    if (call.get_volume().has_value()) this->set_own_volume_(*call.get_volume());
    auto cmd = call.get_command();
    if (cmd == media_player::MEDIA_PLAYER_COMMAND_VOLUME_UP) this->set_own_volume_(this->volume + this->volume_step_);
    if (cmd == media_player::MEDIA_PLAYER_COMMAND_VOLUME_DOWN) this->set_own_volume_(this->volume - this->volume_step_);
    bool volume_only = !call.get_media_url().has_value() &&
                       (!cmd.has_value() || *cmd == media_player::MEDIA_PLAYER_COMMAND_VOLUME_UP ||
                        *cmd == media_player::MEDIA_PLAYER_COMMAND_VOLUME_DOWN);
    if (volume_only) return;
    bool plays = call.get_media_url().has_value() || cmd == media_player::MEDIA_PLAYER_COMMAND_PLAY ||
                 cmd == media_player::MEDIA_PLAYER_COMMAND_TOGGLE;
    if (this->blocked_ && plays) {
      ESP_LOGW("media_url_rewrite", "Not playing while the Bluetooth keyboard is on");
      this->publish_state();
      return;
    }
    auto fwd = this->target_->make_call();
    if (cmd.has_value()) fwd.set_command(*cmd);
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
    this->publish_state();
  }

  void set_own_volume_(float v) {
    this->volume = clamp(v, 0.0f, 1.0f);
    this->volume_pref_.save(&this->volume);
    this->apply_volume_();
    this->publish_state();
  }

  void apply_volume_() {
    for (auto *s : this->volume_speakers_) s->set_volume(this->volume);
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
  std::vector<speaker::Speaker *> volume_speakers_;
  ESPPreferenceObject volume_pref_;
  float volume_step_{0.05f};
  bool enabled_{true};
  bool blocked_{false};
  uint16_t port_{8123};
};

}  // namespace esphome::media_url_rewrite
