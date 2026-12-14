#include "flow-isolation/domain/selection-record.hpp"

namespace conflux::flow_isolation {

std::string describeSelectionState(SelectionState state) {
  switch (state) {
    case SelectionState::Selected: return "Cc harness に選択を登録済み";
    case SelectionState::Rejected: return "Cc harness が選択を拒否";
    case SelectionState::NotConnected: return "Cc harness 未接続 (未配備)";
    case SelectionState::Unknown: return "Cc harness の結果不明";
  }
  return "";
}

void to_json(Json& j, const SelectionRecord& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["sessionId"] = v.sessionId;
  j["variantId"] = v.variantId;
  j["selection"] = v.selection;
  j["state"] = v.state;
  putOpt(j, "detail", v.detail);
  j["requestedAt"] = v.requestedAt;
}
void from_json(const Json& j, SelectionRecord& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "sessionId", v.sessionId);
  getReq(j, "variantId", v.variantId);
  getReq(j, "selection", v.selection);
  getReq(j, "state", v.state);
  getOpt(j, "detail", v.detail);
  getReq(j, "requestedAt", v.requestedAt);
}

}  // namespace conflux::flow_isolation
