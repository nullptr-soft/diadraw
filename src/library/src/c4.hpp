// What the c4 library's kinds check in a document. Private to the library module.

#pragma once

#include <string_view>
#include <vector>

#include "diadraw/library/library.hpp"
#include "diadraw/model/model.hpp"

namespace dd::library {

/// The c4 library's instances that cannot be drawn as written: a `c4:instance` that says no `of`,
/// or whose `of` names an element that is not a system, a container, a database or a queue (or a
/// kind built on one). Each is a warning at the instance, with what to write.
void c4_problems(const Model& model, const LibrarySet& set, std::vector<UnknownReference>& out);

/// Whether an instance can be of `target`: a system, a container, a database or a queue, or a
/// kind built on one.
bool c4_deployable(const Model& model, const KindBaseResolver& bases, const Element& target);
/// Whether `owner`'s element fact `fact` offers only what C4 deploys (c4_deployable): a c4
/// instance's `of`, as its warning says. Another fact offers any element.
bool c4_offers_deployed_only(const Model& model, const Element& owner, std::string_view fact);

}  // namespace dd::library
