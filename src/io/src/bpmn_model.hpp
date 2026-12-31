#pragma once

// Shared knowledge of BPMN 2.0 element types, for import and export (bpmn/model.ts).

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/io/bpmn.hpp"

namespace dd::io::bpmn {

inline constexpr const char* kBpmnNs = "http://www.omg.org/spec/BPMN/20100524/MODEL";
inline constexpr const char* kBpmndiNs = "http://www.omg.org/spec/BPMN/20100524/DI";
inline constexpr const char* kDcNs = "http://www.omg.org/spec/DD/20100524/DC";
inline constexpr const char* kDiNs = "http://www.omg.org/spec/DD/20100524/DI";

/// Whether the BPMN type is an event.
bool is_event(std::string_view t);
/// Whether it is a task or a call activity: an activity that is not a sub-process.
bool is_task(std::string_view t);
/// Whether it is a sub-process of any sort.
bool is_subprocess(std::string_view t);
/// Whether it is a gateway.
bool is_gateway(std::string_view t);
/// Whether it is an activity of a choreography.
bool is_choreography(std::string_view t);
/// Whether it is a node of a conversation.
bool is_conversation(std::string_view t);
/// Whether it is data, or a message drawn as an envelope.
bool is_data(std::string_view t);
/// Whether it is a text annotation or a group.
bool is_artifact(std::string_view t);
/// Whether it is drawn as a line.
bool is_flow(std::string_view t);

/// The tables of types, kinds, triggers, loop types and global tasks are in library/builtin.hpp
/// (`library::bpmn_trigger`, `bpmn_type_for_kind`, …), shared with lowering.
///
/// The bpmn library kind (without its alias) for a BPMN element type: `userTask` → `usertask`,
/// `intermediateCatchEvent` → `catch`. A sub-process triggered by an event is `eventsubprocess`.
/// Nothing for a type that is not drawn as an element.
std::optional<std::string_view> kind_for_type(
    std::string_view type, bool triggered_by_event = false);

/// `standardLoopCharacteristics` and the like, as the `loop` fact's value: standard, parallel or
/// sequential; nothing without loop characteristics.
std::optional<std::string_view> loop_value(std::string_view loop_element, bool sequential);

} // namespace dd::io::bpmn
