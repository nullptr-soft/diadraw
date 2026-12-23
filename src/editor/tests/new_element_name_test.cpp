// The name Add gives a new element of a library kind whose label is a name or starts with one, as
// Google Cloud's products are: kept as written, while a label that is a sentence is lowered.

#include <gtest/gtest.h>

#include "diadraw/editor/editor.hpp"

namespace new_element_name_test {

using dd::editor::new_element_name;

TEST(NewElementName, ALabelThatIsANameKeepsItsCapitals)
{
    EXPECT_EQ(new_element_name("x1", "BigQuery", false), "New BigQuery"); // a capital inside a word
    EXPECT_EQ(
        new_element_name("x1", "Cloud Run", false), "New Cloud Run"); // a later word's capital
    EXPECT_EQ(new_element_name("x1", "Speech to Text", false), "New Speech to Text");
    // Every later word but a joining word starts with a capital, acronyms included.
    EXPECT_EQ(new_element_name("x1", "Cloud SQL", false), "New Cloud SQL");
    EXPECT_EQ(new_element_name("x1", "Vertex AI", false), "New Vertex AI");
    EXPECT_EQ(new_element_name("x1", "Backup for GKE", false), "New Backup for GKE");
}

TEST(NewElementName, ALabelThatIsASentenceIsLoweredWhateverAcronymsItHolds)
{
    EXPECT_EQ(
        new_element_name("x1", "Food ordering AI agent", false), "New food ordering AI agent");
    EXPECT_EQ(new_element_name("x1", "Web, API and database", false), "New web, API and database");
    EXPECT_EQ(
        new_element_name("x1", "Sign in", false), "New sign in"); // joining words alone are no name
    // Nothing says that a one-word label is a name.
    EXPECT_EQ(new_element_name("x1", "Spanner", false), "New spanner");
    EXPECT_EQ(new_element_name("x1", "Accept event action", false), "New accept event action");
}

} // namespace new_element_name_test
