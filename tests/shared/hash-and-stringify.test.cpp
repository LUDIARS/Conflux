// C++-only: the Node built-ins the application layer relied on (createHash('sha256'),
// JSON.stringify number formatting). Expected values were produced with Node 22.
#include <doctest/doctest.h>

#include "shared/js-json.hpp"
#include "shared/sha256.hpp"

using namespace conflux;

TEST_SUITE("node built-ins") {
  TEST_CASE("sha256 hex digests match createHash('sha256')") {
    CHECK(sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    std::string kana;
    for (int i = 0; i < 100; ++i) kana += "あ";
    CHECK(sha256Hex(kana) == "74584a8c919bd13cd6d40144abf2e7e3947dc4c30f8a4df917dcb691e5b89833");
    // receiveProposal's variant slug.
    CHECK("p-" + sha256Hex("di-1").substr(0, 38) == "p-7eadebe40c38c0aa8e4932b8a83b2dbcc47dfc");
  }

  TEST_CASE("JSON.stringify keeps JavaScript number text, as the adoption fingerprint hashes it") {
    Json metrics = Json::object();
    metrics["target"] = "playable";
    metrics["measuredTrials"] = 3;
    metrics["ratingCount"] = 2;
    metrics["ratingScore"] = 0.8333333333333334;
    metrics["criticalBugs"] = 0;
    metrics["failureRate"] = 1e-7;
    const Json v = Json::array({3, 3, 0.75, 0, 0.2, "aaa", nullptr, Json::array({"b", "a"}), metrics, Json::array(), Json::array({"x\u0001"})});
    const auto text = jsJsonStringify(v);
    CHECK(text ==
          R"([3,3,0.75,0,0.2,"aaa",null,["b","a"],{"target":"playable","measuredTrials":3,"ratingCount":2,"ratingScore":0.8333333333333334,"criticalBugs":0,"failureRate":1e-7},[],["x\u0001"]])");
    CHECK(sha256Hex(text) == "b8e9b70a23253fe74093585c6f5132e1336ad2cff4cbda0c96d171552223a854");
  }
}
