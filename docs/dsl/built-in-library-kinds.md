# Kinds of the built-in libraries

C4's further kinds, UML's, BPMN's, DMN's, CMMN's, ER's, the flowchart's, AWS's and Google Cloud's
are their libraries'. Each is written with the alias of an `import` line, as any library kind is:

```
import "uml"
import "flowchart" as fc

model {
  order = uml:class "Order"
  ship = fc:predefined "Ship the order"
}
```

[What the built-in libraries draw](library-drawings.md) says how each kind is drawn.

## How a library's name is written

A library's kind, relationship kind, shape, theme or notation is written `alias:name`, with no
space around the colon:

| What                | Written                |
| ------------------- | ---------------------- |
| A kind              | `uml:class`            |
| A relationship kind | `-[uml:inherits]->`    |
| A shape             | `shape c4:database`    |
| A theme             | `theme acme:corporate` |
| A notation          | `notation er:chen`     |

A dot joins an element's id (`shop.web`), so a name says which it is.

- The old spelling with a dot, `uml.class`, is an error that shows the new one.
- So is a colon where an element goes (`a -> shop:web`), which names the dot.
- A short name such as `class` is an unknown kind, with a warning that says which library has it.

The drawing goes by the library's name, so `import "uml" as u` with `u:class` draws a class too.

## C4

`import "c4"`, C4's further kinds:

| Kinds                            | Names                                                                                          |
| -------------------------------- | ---------------------------------------------------------------------------------------------- |
| Containers, built on `container` | `c4:browserapp`, `c4:mobileapp`                                                                |
| Deployment                       | `c4:environment`, `c4:node` (fact `instances`), `c4:infrastructure`, `c4:instance` (fact `of`) |

## UML

`import "uml"`:

| Kinds          | Names                                                                                                                                                                                                                                                                                                             |
| -------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Classifiers    | `uml:class`, `uml:interface`, `uml:datatype`, `uml:enumeration`, `uml:signal`, `uml:component`, `uml:object`, `uml:part`, `uml:association`, `uml:collaboration`, `uml:collaborationuse`                                                                                                                          |
| Packages       | `uml:package`, `uml:model`, `uml:profile`, `uml:stereotype`                                                                                                                                                                                                                                                       |
| Annotation     | `uml:comment`, `uml:constraint`, `uml:generalizationset`                                                                                                                                                                                                                                                          |
| Deployment     | `uml:node`, `uml:device`, `uml:executionenvironment`, `uml:artifact`, `uml:deploymentspec`                                                                                                                                                                                                                        |
| State machines | `uml:state`, `uml:region`, `uml:initial`, `uml:final`, `uml:shallowhistory`, `uml:deephistory`, `uml:entrypoint`, `uml:exitpoint`, `uml:junction`, `uml:decision`, `uml:terminate`, `uml:fork`, `uml:join`                                                                                                        |
| Activities     | `uml:activity`, `uml:action`, `uml:callbehavior`, `uml:sendsignal`, `uml:acceptevent`, `uml:accepttime`, `uml:objectnode`, `uml:parameternode`, `uml:inputpin`, `uml:outputpin`, `uml:flowfinal`, `uml:merge`, `uml:partition`, `uml:interruptible`, `uml:structured`, `uml:expansionregion`, `uml:expansionnode` |
| Use cases      | `uml:usecase`, `uml:actor`                                                                                                                                                                                                                                                                                        |

## BPMN

`import "bpmn"`:

| Kinds          | Names                                                                                                                                                                                                                                                            |
| -------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Activities     | `bpmn:task`, `bpmn:usertask`, `bpmn:servicetask`, `bpmn:sendtask`, `bpmn:receivetask`, `bpmn:manualtask`, `bpmn:businessruletask`, `bpmn:scripttask`, `bpmn:subprocess`, `bpmn:transaction`, `bpmn:adhocsubprocess`, `bpmn:eventsubprocess`, `bpmn:callactivity` |
| Events         | `bpmn:start`, `bpmn:catch`, `bpmn:throw`, `bpmn:boundary`, `bpmn:end`                                                                                                                                                                                            |
| Gateways       | `bpmn:exclusive`, `bpmn:inclusive`, `bpmn:parallel`, `bpmn:complex`, `bpmn:eventbased`                                                                                                                                                                           |
| Data           | `bpmn:dataobject`, `bpmn:datainput`, `bpmn:dataoutput`, `bpmn:datastore`, `bpmn:message`                                                                                                                                                                         |
| Artifacts      | `bpmn:annotation`, `bpmn:group`                                                                                                                                                                                                                                  |
| Swimlanes      | `bpmn:pool`, `bpmn:lane`                                                                                                                                                                                                                                         |
| Choreographies | `bpmn:choreographytask`, `bpmn:subchoreography`, `bpmn:callchoreography`                                                                                                                                                                                         |
| Conversations  | `bpmn:conversation`, `bpmn:subconversation`, `bpmn:callconversation`                                                                                                                                                                                             |

BPMN's kinds are one per BPMN element. What BPMN draws as a marker on it is a fact the element
states ([The bpmn library](../libraries/bpmn.md) lists the facts).

### What the others are built on

`bpmn:event`, `bpmn:gateway` and `bpmn:data` are what the others are built on, so
`style bpmn:event { … }` and `include bpmn:gateway` reach every event or gateway. No element is
one of them, and declaring one is an error that lists the kinds to write.

### BPMN's lines

A plain `->` between BPMN flow nodes is a sequence flow. The other lines are
`-[bpmn:messageflow]->`, `-[bpmn:association]->`, `-[bpmn:dataassociation]->` and
`-[bpmn:conversationlink]->`.

An association's arrowheads are its `towards` fact: `none`, `target` or `both`.

An association may end on a named line: `note -[bpmn:association]-> pay` is a note on a sequence
flow. Another bpmn line that ends on a line warns, since BPMN has none. The export writes any
line that ends on a line as an association.

### Names before this version

The library's names before this version (`bpmn:user_task`,
`bpmn:intermediate_catch_event_timer`, `-[bpmn:message]->`, …) are errors that show what to write
now: `bpmn:catch trigger timer, or bpmn:boundary trigger timer on the activity it is on`.

| Where the old name is                               | The error                                                                                   |
| --------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| A style rule, a kind declaration or a view selector | Names the kind alone, as these take no facts, and says what its elements are written as now |
| A `shape`                                           | Says to write its elements as the kind                                                      |

## CMMN

`import "cmmn"`:

| Kinds            | Names                                                                                   |
| ---------------- | --------------------------------------------------------------------------------------- |
| The case plan    | `cmmn:caseplan`, `cmmn:stage`, `cmmn:planfragment`                                      |
| Tasks            | `cmmn:task`, `cmmn:humantask`, `cmmn:processtask`, `cmmn:casetask`, `cmmn:decisiontask` |
| A milestone      | `cmmn:milestone`                                                                        |
| Event listeners  | `cmmn:eventlistener`, `cmmn:timereventlistener`, `cmmn:usereventlistener`               |
| A case file item | `cmmn:casefileitem`                                                                     |
| Sentries         | `cmmn:entrycriterion`, `cmmn:exitcriterion`, each `on` a plan item                      |
| An annotation    | `cmmn:annotation`                                                                       |

## DMN

`import "dmn"`: `dmn:decision`, `dmn:businessknowledgemodel`, `dmn:decisionservice`,
`dmn:inputdata`, `dmn:knowledgesource`, `dmn:annotation`, `dmn:group`.

## ER

`import "er"`: `er:entity`, `er:attribute`, `er:relationship`, `er:associative`, `er:category`,
`er:arc`.

## Flowcharts

`import "flowchart" as fc`:

| Kinds                                               | Names                                                                                                                                                                                                        |
| --------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Operations, built on `process`                      | `fc:predefined`, `fc:preparation`, `fc:manual`, `fc:auxiliary`, `fc:merge`, `fc:extract`, `fc:collate`, `fc:sort`, `fc:delay`                                                                                |
| Data and media: `fc:data` and the kinds built on it | `fc:data`, `fc:document`, `fc:documents`, `fc:manualinput`, `fc:card`, `fc:carddeck`, `fc:cardfile`, `fc:papertape`, `fc:tape`, `fc:drum`, `fc:disk`, `fc:internal`, `fc:stored`, `fc:offline`, `fc:display` |
| Flow control                                        | `fc:parallel`, `fc:loop`                                                                                                                                                                                     |
| Annotation                                          | `fc:comment`                                                                                                                                                                                                 |

Since the flowchart's operations are built on `process` and its media on `fc:data`,
`style process { … }` and `include fc:data` reach them all.

## AWS

`import "aws"`:

| Kinds                                                                                    | Names                                                                                                                                                     |
| ---------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| AWS's 302 services by category, built on `database`, `queue`, `container` or `component` | `aws:lambda`, `aws:s3`, `aws:dynamodb`, `aws:sqs`, `aws:eks`, …                                                                                           |
| 445 resources, built on their service's kind                                             | `aws:ec2instance`, `aws:s3bucket`, `aws:iamrole`, …                                                                                                       |
| Other looks, as shapes                                                                   | `aws:users`, `aws:internetalt1`, …                                                                                                                        |
| A service the library does not list                                                      | `aws:service` (fact `category`)                                                                                                                           |
| Groups, built on `group`                                                                 | `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, … |

## Google Cloud

`import "gcp"`:

| Kinds                                                                                             | Names                                                                                              |
| ------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| Google Cloud's 205 products by category, built on `database`, `queue`, `container` or `component` | `gcp:cloudrun`, `gcp:cloudsql`, `gcp:bigquery`, `gcp:pubsub`, `gcp:gke`, …                         |
| A product the library does not list                                                               | `gcp:product` (fact `category`)                                                                    |
| Boundaries, built on `group`                                                                      | `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup`, `gcp:pod` |
