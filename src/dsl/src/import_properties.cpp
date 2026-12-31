// Deletes the import properties' `prop` clauses from the text, without a model: one edit for each
// run of them.

#include "diadraw/dsl/import_properties.hpp"

#include <optional>
#include <string>
#include <utility>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/syntax.hpp"
#include "diadraw/model/model.hpp"

#include "patching.hpp"

namespace dd::dsl {

namespace {

    /// Whether `node` is a whole `prop "key" "value"` clause of an import property.
    bool is_import_clause(std::string_view source, const Node& node)
    {
        if (node.type != NodeType::Prop) {
            return false;
        }
        const auto strings = node.all(NodeType::String);
        return strings.size() >= 2
            && is_import_property(
                unquote(source.substr(strings[0]->from, strings[0]->to - strings[0]->from)));
    }

    /// Adds the edits for the clauses of one element's or line's `statement` to `out`. Clauses with
    /// only whitespace between them go in one edit, so no blank line is left of them.
    void remove_from(std::string_view source, const std::vector<Comment>& comments,
        const Node& statement, ImportPropertyRemoval& out)
    {
        std::vector<TextEdit> edits;
        std::optional<Span> run;
        auto end_run = [&] {
            if (run) {
                edits.push_back(patching::clause_deletion(source, *run));
                run.reset();
            }
        };
        for (const Node& clause : statement.children) {
            if (!is_import_clause(source, clause)) {
                continue;
            }
            ++out.removed;
            if (run && trim(source.substr(run->to, clause.from - run->to)).empty()) {
                run->to = clause.to;
                continue;
            }
            end_run();
            run = Span { clause.from, clause.to };
        }
        end_run();
        if (edits.empty()) {
            return;
        }
        patching::settle_edits(
            source, comments, patching::indent_of(source, statement.from), edits);
        patching::append(out.edits, std::move(edits));
    }

} // namespace

ImportPropertyRemoval remove_import_properties(std::string_view source)
{
    const Tree tree = parse_syntax(source);
    ImportPropertyRemoval out;
    walk(tree.root, [&](const Node& node) {
        if (node.type == NodeType::ElementDecl || node.type == NodeType::Relationship) {
            remove_from(source, tree.comments, node, out);
        }
        return true;
    });
    out.edits = patching::merge_edits(std::move(out.edits));
    return out;
}

} // namespace dd::dsl
