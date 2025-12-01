#include <cpr/cpr.h>
#include <cstdlib>
#include <iostream>
#include <nlohmann/json.hpp>

int main() {
  const char *client_id = std::getenv("GOOGLE_CLIENT_ID");
  const char *client_secret = std::getenv("GOOGLE_CLIENT_SECRET");
  const char *refresh_token = std::getenv("GOOGLE_REFRESH_TOKEN");

  if (!client_id || !client_secret) {
    std::cerr << "Falta GOOGLE_CLIENT_ID o GOOGLE_CLIENT_SECRET\n";
    return 1;
  }

  if (!refresh_token || refresh_token[0] == '\0') {
    std::cout << "Primera vez: abre este enlace y autoriza:\n\n";
    std::cout << "https://accounts.google.com/o/oauth2/v2/auth?"
                 "client_id="
              << client_id
              << "&"
                 "redirect_uri=http://localhost:8080/&"
                 "response_type=code&"
                 "scope=https://www.googleapis.com/auth/gmail.readonly&"
                 "access_type=offline&"
                 "prompt=consent\n\n";
    std::cout << "Google te redirigirá a http://localhost:8080/?code=XXXX\n";
    std::cout
        << "Copia solo el valor de 'code' (el texto largo después de =): ";
    std::string code;
    std::getline(std::cin, code);

    auto resp =
        cpr::Post(cpr::Url{"https://oauth2.googleapis.com/token"},
                  cpr::Payload{{"client_id", client_id},
                               {"client_secret", client_secret},
                               {"code", code},
                               {"grant_type", "authorization_code"},
                               {"redirect_uri", "http://localhost:8080/"}});

    auto j = nlohmann::json::parse(resp.text);
    std::cout << "\nGuarda este refresh_token:\n"
              << j["refresh_token"].get<std::string>() << "\n\n";
    return 0;
  }

  auto token_resp = cpr::Post(cpr::Url{"https://oauth2.googleapis.com/token"},
                              cpr::Payload{{"client_id", client_id},
                                           {"client_secret", client_secret},
                                           {"refresh_token", refresh_token},
                                           {"grant_type", "refresh_token"}});

  std::string access_token =
      nlohmann::json::parse(token_resp.text)["access_token"].get<std::string>();

  auto r = cpr::Get(cpr::Url{"https://gmail.googleapis.com/gmail/v1/users/me/"
                             "messages?maxResults=20"},
                    cpr::Header{{"Authorization", "Bearer " + access_token}});

  if (r.status_code != 200) {
    std::cerr << "Error: " << r.text << "\n";
    return 1;
  }

  for (const auto &m : nlohmann::json::parse(r.text)["messages"]) {
    std::string id = m["id"];

    auto detail = cpr::Get(
        cpr::Url{"https://gmail.googleapis.com/gmail/v1/users/me/messages/" +
                 id},
        cpr::Parameters{{"format", "metadata"},
                        {"metadataHeaders", "Subject"},
                        {"metadataHeaders", "From"}},
        cpr::Header{{"Authorization", "Bearer " + access_token}});

    auto payload = nlohmann::json::parse(detail.text)["payload"];
    std::string subject = "Sin asunto";
    std::string from = "Desconocido";

    for (const auto &h : payload["headers"]) {
      if (h["name"] == "Subject") subject = h["value"];
      if (h["name"] == "From") from = h["value"];
    }

    std::cout << "ID: " << id << "\n";
    std::cout << "From: " << from << "\n";
    std::cout << "Subject: " << subject << "\n";
    std::cout << std::string(50, '-') << "\n";
  }
}
