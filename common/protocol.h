#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace protocol {
  enum TcpMsgType: uint8_t {
    MSG_JOIN    = 1,
    MSG_INPUT   = 2,
    MSG_LEAVE   = 3,

    MSG_WELCOME = 4,
    MSG_STATE   = 5,
    MSG_DIED    = 6,
    MSG_SPLIT = 7,

  };

  // РљРѕРЅСЃС‚Р°РЅС‚С‹ РґР»СЏ РІР°Р»РёРґР°С†РёРё РЅР° СЃРµСЂРІРµСЂРµ
  constexpr std::size_t TCP_HEADER_SIZE = 3;
  constexpr std::size_t JOIN_SIZE = 2;
  constexpr std::size_t INPUT_SIZE = 8;
  constexpr std::size_t MAX_NAME_LEN = 32;
  constexpr float WORLD_SIZE = 3000.0f;

  struct PlayerState { uint32_t id; float x, y, radius; uint32_t score; std::string name; };
  struct FoodState   { uint32_t id; float x, y; };

  struct JoinMsg     { std::string name; };
    struct InputMsg    { float x, y; };
    struct WelcomeMsg  { uint32_t id; };
    struct DiedMsg     { uint32_t id; };
    struct StateMsg    { std::vector<PlayerState> players; std::vector<FoodState> food; };

    std::vector<uint8_t> frame(uint8_t type, const std::vector<uint8_t>& payload);

    std::vector<uint8_t> make_join(const std::string& name);
    std::vector<uint8_t> make_input(float x, float y);
    std::vector<uint8_t> make_leave();
    std::vector<uint8_t> make_split();
    std::vector<uint8_t> make_welcome(uint32_t id);
    std::vector<uint8_t> make_died(uint32_t id);
    std::vector<uint8_t> make_state(const std::vector<PlayerState>&  ps,
                                    const std::vector<FoodState>& fs);
  
  bool parse_join(const std::vector<uint8_t>& p, JoinMsg& out);
  bool parse_input(const std::vector<uint8_t>& p, InputMsg& out);
  bool parse_welcome(const std::vector<uint8_t>& p, WelcomeMsg& out);
  bool parse_died(const std::vector<uint8_t>& p, DiedMsg& out);
  bool parse_state(const std::vector<uint8_t>& p, StateMsg& out);


  bool extractFrame(std::string& buffer, uint8_t& type, std::vector<uint8_t>& payload);
}
  

  



