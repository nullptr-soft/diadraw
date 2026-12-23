// The draw.io BPMN mapping, checked against every entry of draw.io's BPMN 2.0 palette that draws a
// symbol of BPMN 2.0.2's depiction tables (clause 12.3). The cases come from the project's
// specs/bpmn/drawio-map.json and diadraw-model-map.json: the palette entry's BPMN keys, and the
// kind and facts the spec's row stands for.

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "../src/drawio_bpmn.hpp"

namespace drawio_bpmn_test {

namespace {

    using Fact = dd::io::drawio_bpmn::NamedValue;
    using dd::io::drawio_bpmn::Values;
    namespace bpmn = dd::io::drawio_bpmn;

    struct Parsed {
        std::vector<std::string> names;
        Values values;
    };

    Parsed parse(std::string_view style)
    {
        Parsed p;
        while (!style.empty()) {
            auto semi = style.find(';');
            std::string_view part = style.substr(0, semi);
            style = semi == std::string_view::npos ? std::string_view() : style.substr(semi + 1);
            if (part.empty()) {
                continue;
            }
            if (auto eq = part.find('='); eq != std::string_view::npos) {
                p.values.emplace_back(
                    std::string(part.substr(0, eq)), std::string(part.substr(eq + 1)));
            } else {
                p.names.emplace_back(part);
            }
        }
        return p;
    }

    struct Case {
        const char* id;
        const char* style;
        bool children;
        const char* kind;
        std::vector<Fact> facts;
        std::optional<bpmn::StartEvent> start;
    };

    const std::vector<Case>& palette_cases()
    {
        static const std::vector<Case> cases {
            { "shape-001", "shape=mxgraph.bpmn.task2;taskMarker=abstract;isLoopStandard=1;", false,
                "task", std::vector<Fact> { { "loop", "standard" } }, std::nullopt },
            { "shape-002", "shape=mxgraph.bpmn.task2;taskMarker=abstract;isLoopMultiParallel=1;",
                false, "task", std::vector<Fact> { { "loop", "parallel" } }, std::nullopt },
            { "shape-003", "shape=mxgraph.bpmn.task2;taskMarker=abstract;isLoopMultiSeq=1;", false,
                "task", std::vector<Fact> { { "loop", "sequential" } }, std::nullopt },
            { "shape-004", "shape=mxgraph.bpmn.task2;taskMarker=abstract;isLoopComp=1;", false,
                "task", std::vector<Fact> { { "compensation", "true" } }, std::nullopt },
            { "shape-005", "shape=mxgraph.bpmn.task2;taskMarker=abstract;", false, "task",
                std::vector<Fact> { }, std::nullopt },
            { "shape-006", "shape=mxgraph.bpmn.task2;taskMarker=service;", false, "servicetask",
                std::vector<Fact> { }, std::nullopt },
            { "shape-007", "shape=mxgraph.bpmn.task2;taskMarker=send;", false, "sendtask",
                std::vector<Fact> { }, std::nullopt },
            { "shape-008", "shape=mxgraph.bpmn.task2;taskMarker=receive;", false, "receivetask",
                std::vector<Fact> { }, std::nullopt },
            { "shape-009", "shape=mxgraph.bpmn.task2;taskMarker=user;", false, "usertask",
                std::vector<Fact> { }, std::nullopt },
            { "shape-010", "shape=mxgraph.bpmn.task2;taskMarker=manual;", false, "manualtask",
                std::vector<Fact> { }, std::nullopt },
            { "shape-011", "shape=mxgraph.bpmn.task2;taskMarker=businessRule;", false,
                "businessruletask", std::vector<Fact> { }, std::nullopt },
            { "shape-012", "shape=mxgraph.bpmn.task2;taskMarker=script;", false, "scripttask",
                std::vector<Fact> { }, std::nullopt },
            { "shape-013", "shape=mxgraph.bpmn.task2;taskMarker=abstract;isLoopSub=1;", false,
                "subprocess", std::vector<Fact> { }, std::nullopt },
            { "shape-015", "shape=mxgraph.bpmn.task2;taskMarker=abstract;isAdHoc=1;isLoopSub=1;",
                false, "adhocsubprocess", std::vector<Fact> { }, std::nullopt },
            { "shape-016", "shape=mxgraph.bpmn.task2;taskMarker=abstract;isAdHoc=1;", true,
                "adhocsubprocess", std::vector<Fact> { }, std::nullopt },
            { "shape-017",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=transaction;isLoopSub="
                "1;",
                false, "transaction", std::vector<Fact> { }, std::nullopt },
            { "shape-018",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=transaction;", true,
                "transaction", std::vector<Fact> { }, std::nullopt },
            { "shape-019",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventNonint;symbol=message;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "message", false } },
            { "shape-020",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventInt;symbol=message;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "message", true } },
            { "shape-021",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventNonint;symbol=timer;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "timer", false } },
            { "shape-022",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventInt;symbol=timer;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "timer", true } },
            { "shape-023",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventNonint;symbol=conditional;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "conditional", false } },
            { "shape-024",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventInt;symbol=conditional;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "conditional", true } },
            { "shape-025",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventNonint;symbol=signal;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "signal", false } },
            { "shape-026",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventInt;symbol=signal;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "signal", true } },
            { "shape-027",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventNonint;symbol=multiple;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "multiple", false } },
            { "shape-028",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventInt;symbol=multiple;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "multiple", true } },
            { "shape-029",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventNonint;symbol=parallelMultiple;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "parallelmultiple", false } },
            { "shape-030",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventInt;symbol=parallelMultiple;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "parallelmultiple", true } },
            { "shape-031",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventNonint;symbol=escalation;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "escalation", false } },
            { "shape-032",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventInt;symbol=escalation;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "escalation", true } },
            { "shape-033",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventInt;symbol=error;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "error", true } },
            { "shape-034",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;bpmnShapeType=subprocess;isLoopSub=1;"
                "outline=eventInt;symbol=compensation;",
                false, "eventsubprocess", std::vector<Fact> { },
                bpmn::StartEvent { "compensation", true } },
            { "shape-035", "shape=mxgraph.bpmn.task2;bpmnShapeType=call;", false, "callactivity",
                std::vector<Fact> { { "calls", "task" } }, std::nullopt },
            { "shape-036", "shape=mxgraph.bpmn.task2;bpmnShapeType=call;taskMarker=user;", false,
                "callactivity", std::vector<Fact> { { "calls", "usertask" } }, std::nullopt },
            { "shape-037", "shape=mxgraph.bpmn.task2;bpmnShapeType=call;taskMarker=manual;", false,
                "callactivity", std::vector<Fact> { { "calls", "manualtask" } }, std::nullopt },
            { "shape-038", "shape=mxgraph.bpmn.task2;bpmnShapeType=call;taskMarker=businessRule;",
                false, "callactivity", std::vector<Fact> { { "calls", "businessruletask" } },
                std::nullopt },
            { "shape-039",
                "shape=mxgraph.bpmn.task2;taskMarker=abstract;outline=none;symbol=general;"
                "bpmnShapeType=subprocess;isLoopSub=0;",
                false, "eventsubprocess", std::vector<Fact> { }, std::nullopt },
            { "shape-040", "shape=mxgraph.bpmn.task2;bpmnShapeType=call;isLoopSub=1;", false,
                "callactivity", std::vector<Fact> { { "calls", "process" } }, std::nullopt },
            { "shape-041", "shape=mxgraph.bpmn.task2;bpmnShapeType=call;taskMarker=script;", false,
                "callactivity", std::vector<Fact> { { "calls", "scripttask" } }, std::nullopt },
            { "shape-043", "shape=mxgraph.bpmn.data2;", false, "dataobject", std::vector<Fact> { },
                std::nullopt },
            { "shape-044", "shape=mxgraph.bpmn.data2;bpmnTransferType=none;isCollection=1;", false,
                "dataobject", std::vector<Fact> { { "collection", "true" } }, std::nullopt },
            { "shape-045", "shape=mxgraph.bpmn.data2;bpmnTransferType=input;", false, "datainput",
                std::vector<Fact> { }, std::nullopt },
            { "shape-046", "shape=mxgraph.bpmn.data2;bpmnTransferType=input;isCollection=1;", false,
                "datainput", std::vector<Fact> { { "collection", "true" } }, std::nullopt },
            { "shape-047", "shape=mxgraph.bpmn.data2;bpmnTransferType=output;", false, "dataoutput",
                std::vector<Fact> { }, std::nullopt },
            { "shape-048", "shape=mxgraph.bpmn.data2;bpmnTransferType=output;isCollection=1;",
                false, "dataoutput", std::vector<Fact> { { "collection", "true" } }, std::nullopt },
            { "shape-049", "shape=datastore;", false, "datastore", std::vector<Fact> { },
                std::nullopt },
            { "shape-050",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=standard;symbol="
                "general;",
                false, "start", std::vector<Fact> { }, std::nullopt },
            { "shape-051",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=standard;symbol="
                "message;",
                false, "start", std::vector<Fact> { { "trigger", "message" } }, std::nullopt },
            { "shape-052",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=eventNonint;symbol="
                "message;",
                false, "start",
                std::vector<Fact> { { "trigger", "message" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-053",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=standard;symbol="
                "timer;",
                false, "start", std::vector<Fact> { { "trigger", "timer" } }, std::nullopt },
            { "shape-054",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=eventNonint;symbol="
                "timer;",
                false, "start",
                std::vector<Fact> { { "trigger", "timer" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-055",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=standard;symbol="
                "conditional;",
                false, "start", std::vector<Fact> { { "trigger", "conditional" } }, std::nullopt },
            { "shape-056",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=eventNonint;symbol="
                "conditional;",
                false, "start",
                std::vector<Fact> { { "trigger", "conditional" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-057",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=standard;symbol="
                "signal;",
                false, "start", std::vector<Fact> { { "trigger", "signal" } }, std::nullopt },
            { "shape-058",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=eventNonint;symbol="
                "signal;",
                false, "start",
                std::vector<Fact> { { "trigger", "signal" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-059",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=standard;symbol="
                "multiple;",
                false, "start", std::vector<Fact> { { "trigger", "multiple" } }, std::nullopt },
            { "shape-060",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=eventNonint;symbol="
                "multiple;",
                false, "start",
                std::vector<Fact> { { "trigger", "multiple" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-061",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=eventInt;symbol="
                "parallelMultiple;",
                false, "start", std::vector<Fact> { { "trigger", "parallelmultiple" } },
                std::nullopt },
            { "shape-062",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=eventNonint;symbol="
                "parallelMultiple;",
                false, "start",
                std::vector<Fact> {
                    { "trigger", "parallelmultiple" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-063",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=eventInt;symbol="
                "escalation;",
                false, "start", std::vector<Fact> { { "trigger", "escalation" } }, std::nullopt },
            { "shape-064",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=eventNonint;symbol="
                "escalation;",
                false, "start",
                std::vector<Fact> { { "trigger", "escalation" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-065",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=eventInt;symbol="
                "error;",
                false, "start", std::vector<Fact> { { "trigger", "error" } }, std::nullopt },
            { "shape-066",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=eventInt;symbol="
                "compensation;",
                false, "start", std::vector<Fact> { { "trigger", "compensation" } }, std::nullopt },
            { "shape-067",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=throwing;symbol="
                "general;",
                false, "throw", std::vector<Fact> { }, std::nullopt },
            { "shape-068",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=catching;symbol="
                "message;",
                false, "catch", std::vector<Fact> { { "trigger", "message" } }, std::nullopt },
            { "shape-069",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundInt;symbol="
                "message;",
                false, "boundary", std::vector<Fact> { { "trigger", "message" } }, std::nullopt },
            { "shape-070",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundNonint;symbol="
                "message;",
                false, "boundary",
                std::vector<Fact> { { "trigger", "message" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-071",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=throwing;symbol="
                "message;",
                false, "throw", std::vector<Fact> { { "trigger", "message" } }, std::nullopt },
            { "shape-072",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=catching;symbol="
                "timer;",
                false, "catch", std::vector<Fact> { { "trigger", "timer" } }, std::nullopt },
            { "shape-073",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundInt;symbol="
                "timer;",
                false, "boundary", std::vector<Fact> { { "trigger", "timer" } }, std::nullopt },
            { "shape-074",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundNonint;symbol="
                "timer;",
                false, "boundary",
                std::vector<Fact> { { "trigger", "timer" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-075",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=catching;symbol="
                "conditional;",
                false, "catch", std::vector<Fact> { { "trigger", "conditional" } }, std::nullopt },
            { "shape-076",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundInt;symbol="
                "conditional;",
                false, "boundary", std::vector<Fact> { { "trigger", "conditional" } },
                std::nullopt },
            { "shape-077",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundNonint;symbol="
                "conditional;",
                false, "boundary",
                std::vector<Fact> { { "trigger", "conditional" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-078",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=catching;symbol="
                "signal;",
                false, "catch", std::vector<Fact> { { "trigger", "signal" } }, std::nullopt },
            { "shape-079",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundInt;symbol="
                "signal;",
                false, "boundary", std::vector<Fact> { { "trigger", "signal" } }, std::nullopt },
            { "shape-080",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundNonint;symbol="
                "signal;",
                false, "boundary",
                std::vector<Fact> { { "trigger", "signal" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-081",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=throwing;symbol="
                "signal;",
                false, "throw", std::vector<Fact> { { "trigger", "signal" } }, std::nullopt },
            { "shape-082",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=catching;symbol="
                "multiple;",
                false, "catch", std::vector<Fact> { { "trigger", "multiple" } }, std::nullopt },
            { "shape-083",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundInt;symbol="
                "multiple;",
                false, "boundary", std::vector<Fact> { { "trigger", "multiple" } }, std::nullopt },
            { "shape-084",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundNonint;symbol="
                "multiple;",
                false, "boundary",
                std::vector<Fact> { { "trigger", "multiple" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-085",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=throwing;symbol="
                "multiple;",
                false, "throw", std::vector<Fact> { { "trigger", "multiple" } }, std::nullopt },
            { "shape-086",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=catching;symbol="
                "parallelMultiple;",
                false, "catch", std::vector<Fact> { { "trigger", "parallelmultiple" } },
                std::nullopt },
            { "shape-087",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundInt;symbol="
                "parallelMultiple;",
                false, "boundary", std::vector<Fact> { { "trigger", "parallelmultiple" } },
                std::nullopt },
            { "shape-088",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundNonint;symbol="
                "parallelMultiple;",
                false, "boundary",
                std::vector<Fact> {
                    { "trigger", "parallelmultiple" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-090",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundInt;symbol="
                "escalation;",
                false, "boundary", std::vector<Fact> { { "trigger", "escalation" } },
                std::nullopt },
            { "shape-091",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundNonint;symbol="
                "escalation;",
                false, "boundary",
                std::vector<Fact> { { "trigger", "escalation" }, { "interrupting", "false" } },
                std::nullopt },
            { "shape-092",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=throwing;symbol="
                "escalation;",
                false, "throw", std::vector<Fact> { { "trigger", "escalation" } }, std::nullopt },
            { "shape-093",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundInt;symbol="
                "error;",
                false, "boundary", std::vector<Fact> { { "trigger", "error" } }, std::nullopt },
            { "shape-094",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundInt;symbol="
                "compensation;",
                false, "boundary", std::vector<Fact> { { "trigger", "compensation" } },
                std::nullopt },
            { "shape-095",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=throwing;symbol="
                "compensation;",
                false, "throw", std::vector<Fact> { { "trigger", "compensation" } }, std::nullopt },
            { "shape-096",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=catching;symbol=link;",
                false, "catch", std::vector<Fact> { { "trigger", "link" } }, std::nullopt },
            { "shape-097",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=throwing;symbol=link;",
                false, "throw", std::vector<Fact> { { "trigger", "link" } }, std::nullopt },
            { "shape-098",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=boundInt;symbol="
                "cancel;",
                false, "boundary", std::vector<Fact> { { "trigger", "cancel" } }, std::nullopt },
            { "shape-099",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=end;symbol="
                "terminate2;",
                false, "end", std::vector<Fact> { }, std::nullopt },
            { "shape-100",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=end;symbol=message;",
                false, "end", std::vector<Fact> { { "trigger", "message" } }, std::nullopt },
            { "shape-101",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=end;symbol=signal;",
                false, "end", std::vector<Fact> { { "trigger", "signal" } }, std::nullopt },
            { "shape-102",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=end;symbol=multiple;",
                false, "end", std::vector<Fact> { { "trigger", "multiple" } }, std::nullopt },
            { "shape-103",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=end;symbol="
                "escalation;",
                false, "end", std::vector<Fact> { { "trigger", "escalation" } }, std::nullopt },
            { "shape-104",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=end;symbol=error;",
                false, "end", std::vector<Fact> { { "trigger", "error" } }, std::nullopt },
            { "shape-105",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=end;symbol="
                "compensation;",
                false, "end", std::vector<Fact> { { "trigger", "compensation" } }, std::nullopt },
            { "shape-106",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=end;symbol=cancel;",
                false, "end", std::vector<Fact> { { "trigger", "cancel" } }, std::nullopt },
            { "shape-107",
                "shape=mxgraph.bpmn.event;perimeter=ellipsePerimeter;outline=end;symbol=terminate;",
                false, "end", std::vector<Fact> { { "trigger", "terminate" } }, std::nullopt },
            { "shape-108",
                "shape=mxgraph.bpmn.gateway2;perimeter=rhombusPerimeter;outline=none;symbol=none;",
                false, "exclusive", std::vector<Fact> { }, std::nullopt },
            { "shape-109",
                "shape=mxgraph.bpmn.gateway2;perimeter=rhombusPerimeter;outline=none;symbol=none;"
                "gwType=exclusive;",
                false, "exclusive", std::vector<Fact> { }, std::nullopt },
            { "shape-110",
                "shape=mxgraph.bpmn.gateway2;perimeter=rhombusPerimeter;outline=end;symbol="
                "general;",
                false, "inclusive", std::vector<Fact> { }, std::nullopt },
            { "shape-111",
                "shape=mxgraph.bpmn.gateway2;perimeter=rhombusPerimeter;outline=none;symbol=none;"
                "gwType=parallel;",
                false, "parallel", std::vector<Fact> { }, std::nullopt },
            { "shape-112",
                "shape=mxgraph.bpmn.gateway2;perimeter=rhombusPerimeter;outline=none;symbol=none;"
                "gwType=complex;",
                false, "complex", std::vector<Fact> { }, std::nullopt },
            { "shape-113",
                "shape=mxgraph.bpmn.gateway2;perimeter=rhombusPerimeter;outline=catching;symbol="
                "multiple;",
                false, "eventbased", std::vector<Fact> { }, std::nullopt },
            { "shape-114",
                "shape=mxgraph.bpmn.gateway2;perimeter=rhombusPerimeter;outline=standard;symbol="
                "multiple;",
                false, "eventbased", std::vector<Fact> { { "instantiate", "true" } },
                std::nullopt },
            { "shape-119",
                "shape=mxgraph.bpmn.gateway2;perimeter=rhombusPerimeter;outline=standard;symbol="
                "parallelMultiple;",
                false, "eventbased",
                std::vector<Fact> { { "instantiate", "true" }, { "parallel", "true" } },
                std::nullopt },
            { "shape-161",
                "shape=mxgraph.bpmn.conversation2;perimeter=hexagonPerimeter2;bpmnConversationType="
                "conv;",
                false, "conversation", std::vector<Fact> { }, std::nullopt },
            { "shape-162",
                "shape=mxgraph.bpmn.conversation2;perimeter=hexagonPerimeter2;bpmnConversationType="
                "conv;isLoopSub=1;",
                false, "subconversation", std::vector<Fact> { }, std::nullopt },
            { "shape-163",
                "shape=mxgraph.bpmn.conversation2;perimeter=hexagonPerimeter2;bpmnConversationType="
                "call;",
                false, "callconversation", std::vector<Fact> { { "calls", "conversation" } },
                std::nullopt },
            { "shape-164",
                "shape=mxgraph.bpmn.conversation2;perimeter=hexagonPerimeter2;bpmnConversationType="
                "call;isLoopSub=1;",
                false, "callconversation", std::vector<Fact> { { "calls", "collaboration" } },
                std::nullopt },
        };
        return cases;
    }

    TEST(DrawioBpmn, EveryPaletteSymbolHasItsKindAndFacts)
    {
        for (const Case& c : palette_cases()) {
            SCOPED_TRACE(std::string(c.id) + " " + c.style);
            Parsed p = parse(c.style);
            bpmn::Context context;
            context.bpmn_page = true;
            context.has_children = c.children;
            auto k = bpmn::vertex_kind(p.names, p.values, context);
            ASSERT_TRUE(k.has_value());
            EXPECT_EQ(k->kind, c.kind);
            EXPECT_EQ(k->facts, c.facts);
            EXPECT_FALSE(k->approximate);
            EXPECT_EQ(k->markerless, std::string_view(c.id) == "shape-108"); // the plain diamond
            EXPECT_EQ(k->boundary, k->kind == "boundary");
            EXPECT_EQ(k->start.has_value(), c.start.has_value());
            if (k->start && c.start) {
                EXPECT_EQ(k->start->trigger, c.start->trigger);
                EXPECT_EQ(k->start->interrupting, c.start->interrupting);
            }
        }
    }

    TEST(DrawioBpmn, GatewaysWithEventMarkersAreApproximate)
    {
        Parsed p = parse("shape=mxgraph.bpmn.gateway2;outline=boundInt;symbol=message;");
        auto k = bpmn::vertex_kind(p.names, p.values, { .bpmn_page = true });
        ASSERT_TRUE(k);
        EXPECT_EQ(k->kind, "exclusive");
        EXPECT_TRUE(k->approximate);
        EXPECT_TRUE(k->markerless);
    }

    TEST(DrawioBpmn, Bpmn1ShapesReadTheirSymbol)
    {
        Parsed gw = parse(
            "shape=mxgraph.bpmn.shape;perimeter=rhombusPerimeter;outline=none;symbol=parallelGw;");
        auto g = bpmn::vertex_kind(gw.names, gw.values, { });
        ASSERT_TRUE(g);
        EXPECT_EQ(g->kind, "parallel");
        Parsed ev = parse("shape=mxgraph.bpmn.shape;perimeter=ellipsePerimeter;outline=boundNonint;"
                          "symbol=timer;");
        auto e = bpmn::vertex_kind(ev.names, ev.values, { });
        ASSERT_TRUE(e);
        EXPECT_EQ(e->kind, "boundary");
        EXPECT_EQ(
            e->facts, (std::vector<Fact> { { "trigger", "timer" }, { "interrupting", "false" } }));
    }

    TEST(DrawioBpmn, GeneralShapesAreBpmnOnlyOnABpmnPage)
    {
        for (const char* style : { "swimlane;horizontal=0;", "shape=datastore;", "shape=message;",
                 "shape=mxgraph.flowchart.annotation_2;",
                 "rounded=1;dashed=1;fillColor=none;dashPattern=8 3 1 3;strokeWidth=2;" }) {
            SCOPED_TRACE(style);
            Parsed p = parse(style);
            EXPECT_FALSE(bpmn::vertex_kind(p.names, p.values, { }));
            EXPECT_TRUE(bpmn::vertex_kind(p.names, p.values, { .bpmn_page = true }));
        }
    }

    TEST(DrawioBpmn, OuterSwimlaneIsAPoolAndInnerALane)
    {
        Parsed pool = parse("shape=mxgraph.bpmn.swimlane;horizontal=0;isCollection=1;");
        auto p = bpmn::vertex_kind(pool.names, pool.values, { .bpmn_page = true });
        ASSERT_TRUE(p);
        EXPECT_EQ(p->kind, "pool");
        EXPECT_EQ(p->facts, (std::vector<Fact> { { "multiple", "true" } }));
        Parsed lane = parse("swimlane;horizontal=0;");
        auto l = bpmn::vertex_kind(
            lane.names, lane.values, { .bpmn_page = true, .in_swimlane = true });
        ASSERT_TRUE(l);
        EXPECT_EQ(l->kind, "lane");
        EXPECT_TRUE(l->facts.empty());
    }

    TEST(DrawioBpmn, ExpandedActivitiesBySubProcessOrCall)
    {
        Parsed task = parse("shape=mxgraph.bpmn.task2;taskMarker=abstract;");
        auto t = bpmn::vertex_kind(
            task.names, task.values, { .bpmn_page = true, .has_children = true });
        ASSERT_TRUE(t);
        EXPECT_EQ(t->kind, "subprocess");
        Parsed call = parse("shape=mxgraph.bpmn.task2;bpmnShapeType=call;");
        auto c = bpmn::vertex_kind(
            call.names, call.values, { .bpmn_page = true, .has_children = true });
        ASSERT_TRUE(c);
        EXPECT_EQ(c->facts, (std::vector<Fact> { { "calls", "process" } }));
    }

    TEST(DrawioBpmn, BoundaryEventsAndUnknownMarkers)
    {
        EXPECT_TRUE(bpmn::is_boundary_event(
            parse("shape=mxgraph.bpmn.event;outline=boundNonint;symbol=timer;").values));
        EXPECT_FALSE(bpmn::is_boundary_event(
            parse("shape=mxgraph.bpmn.event;outline=catching;symbol=timer;").values));
        EXPECT_FALSE(bpmn::is_boundary_event(parse("ellipse;outline=boundInt;").values));
        // An event outline or symbol draw.io does not have is no bpmn kind: the shape stays as
        // drawn.
        Parsed odd = parse("shape=mxgraph.bpmn.event;outline=sparkly;symbol=timer;");
        EXPECT_FALSE(bpmn::vertex_kind(odd.names, odd.values, { .bpmn_page = true }));
        Parsed star = parse("shape=mxgraph.bpmn.event;outline=standard;symbol=unicorn;");
        EXPECT_FALSE(bpmn::vertex_kind(star.names, star.values, { .bpmn_page = true }));
    }

    TEST(DrawioBpmn, StartAndEndEventsComeFromTheOneClassifier)
    {
        EXPECT_TRUE(bpmn::is_start_or_end_event(
            parse("shape=mxgraph.bpmn.event;outline=standard;symbol=general;").values));
        EXPECT_TRUE(bpmn::is_start_or_end_event(
            parse("shape=mxgraph.bpmn.event;outline=end;symbol=terminate;").values));
        EXPECT_TRUE(bpmn::is_start_or_end_event(
            parse("shape=mxgraph.bpmn.shape;outline=end;symbol=general;").values));
        // draw.io's BPMN 1 inclusive and event-based gateways share the events' outlines.
        EXPECT_FALSE(bpmn::is_start_or_end_event(
            parse("shape=mxgraph.bpmn.shape;perimeter=rhombusPerimeter;outline=end;symbol=general;")
                .values));
        EXPECT_FALSE(bpmn::is_start_or_end_event(parse(
            "shape=mxgraph.bpmn.shape;perimeter=rhombusPerimeter;outline=standard;symbol=multiple;")
                .values));
        EXPECT_FALSE(bpmn::is_start_or_end_event(
            parse("shape=mxgraph.bpmn.event;outline=standard;symbol=unicorn;").values));
    }

    TEST(DrawioBpmn, DataStates)
    {
        EXPECT_EQ(bpmn::split_state("Order [approved]"),
            (std::pair<std::string, std::optional<std::string>> { "Order", "approved" }));
        EXPECT_EQ(bpmn::split_state(" Order "),
            (std::pair<std::string, std::optional<std::string>> { "Order", std::nullopt }));
        EXPECT_EQ(bpmn::split_state("[x]"),
            (std::pair<std::string, std::optional<std::string>> { "[x]", std::nullopt }));
        EXPECT_EQ(bpmn::split_state("Order []"),
            (std::pair<std::string, std::optional<std::string>> { "Order []", std::nullopt }));
        EXPECT_EQ(bpmn::split_state("Order [a [b]]"),
            (std::pair<std::string, std::optional<std::string>> { "Order", "a [b]" }));
        EXPECT_EQ(bpmn::split_state("a [b] c]"),
            (std::pair<std::string, std::optional<std::string>> { "a [b] c]", std::nullopt }));
        EXPECT_EQ(bpmn::split_state("Order\t[paid]\r"),
            (std::pair<std::string, std::optional<std::string>> { "Order", "paid" }));
    }

    TEST(DrawioBpmn, Choreographies)
    {
        Parsed container = parse("rounded=1;container=1;childLayout=stackLayout;");
        Parsed thick = parse("rounded=1;container=1;childLayout=stackLayout;strokeWidth=8;");
        Parsed band = parse("shape=mxgraph.basic.rect;rectStyle=rounded;");
        Parsed task = parse("shape=mxgraph.bpmn.task2;taskMarker=abstract;isLoopMultiSeq=1;");
        Parsed sub = parse("shape=mxgraph.bpmn.task2;taskMarker=abstract;isLoopSub=1;");
        EXPECT_TRUE(
            bpmn::is_choreography(container.values, { &band.values, &task.values, &band.values }));
        EXPECT_FALSE(bpmn::is_choreography(container.values, { &task.values }));
        EXPECT_FALSE(
            bpmn::is_choreography(band.values, { &band.values, &task.values, &band.values }));

        auto c = bpmn::choreography(
            container.values, task.values, { { "Buyer", false }, { "Seller", true } });
        EXPECT_EQ(c.kind.kind, "choreographytask");
        EXPECT_EQ(c.kind.facts, (std::vector<Fact> { { "loop", "sequential" } }));
        EXPECT_EQ(c.participants, (std::vector<std::string> { "Buyer", "Seller" }));
        EXPECT_EQ(c.initiator, "Buyer");

        auto s = bpmn::choreography(
            container.values, sub.values, { { "Bank", true }, { "Buyer", false } });
        EXPECT_EQ(s.kind.kind, "subchoreography");
        EXPECT_EQ(s.initiator, "Buyer");

        auto call = bpmn::choreography(thick.values, sub.values, { { "A", false }, { "B", true } });
        EXPECT_EQ(call.kind.kind, "callchoreography");
        EXPECT_EQ(call.kind.facts, (std::vector<Fact> { { "calls", "choreography" } }));
    }

    TEST(DrawioBpmn, Lines)
    {
        auto line = [](const char* style, std::string_view label = "", std::string_view s = "task",
                        std::string_view t = "task") {
            Parsed p = parse(style);
            return bpmn::line_kind(p.values, label, s, t);
        };
        auto seq = line("edgeStyle=elbowEdgeStyle;endArrow=blockThin;endFill=1;");
        EXPECT_EQ(seq.kind, "");
        EXPECT_TRUE(seq.facts.empty());
        auto cond = line(
            "endArrow=blockThin;endFill=1;startArrow=diamondThin;startFill=0;", "amount > 100");
        EXPECT_EQ(cond.facts, (std::vector<Fact> { { "condition", "amount > 100" } }));
        EXPECT_TRUE(cond.notation_start);
        EXPECT_FALSE(seq.notation_start);
        auto def = line("endArrow=blockThin;endFill=1;startArrow=dash;startFill=0;");
        EXPECT_EQ(def.facts, (std::vector<Fact> { { "default", "true" } }));
        EXPECT_EQ(line("dashed=1;endArrow=blockThin;endFill=1;startArrow=oval;startFill=0;").kind,
            "messageflow");
        EXPECT_EQ(line("shape=link;").kind, "conversationlink");
        auto assoc = line(
            "dashed=1;dashPattern=1 4;endArrow=none;startArrow=none;", "", "annotation", "task");
        EXPECT_EQ(assoc.kind, "association");
        EXPECT_TRUE(assoc.facts.empty());
        auto one = line("dashed=1;dashPattern=1 4;endArrow=openThin;startArrow=none;", "",
            "annotation", "task");
        EXPECT_EQ(one.facts, (std::vector<Fact> { { "towards", "target" } }));
        EXPECT_FALSE(one.reversed);
        auto back = line("dashed=1;dashPattern=1 4;endArrow=none;startArrow=openThin;", "",
            "annotation", "task");
        EXPECT_EQ(back.facts, (std::vector<Fact> { { "towards", "target" } }));
        EXPECT_TRUE(back.reversed);
        auto both = line("dashed=1;dashPattern=1 4;endArrow=openThin;startArrow=openThin;", "",
            "annotation", "task");
        EXPECT_EQ(both.facts, (std::vector<Fact> { { "towards", "both" } }));
        EXPECT_EQ(
            line("dashed=1;dashPattern=1 4;endArrow=openThin;", "", "task", "dataobject").kind,
            "dataassociation");
        EXPECT_EQ(line("dashed=1;dashPattern=1 4;endArrow=none;", "", "datastore", "task").kind,
            "dataassociation");
    }

} // namespace

} // namespace drawio_bpmn_test
