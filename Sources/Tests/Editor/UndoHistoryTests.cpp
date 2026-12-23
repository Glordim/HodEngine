#include <gtest/gtest.h>

#include <HodEngine/Editor/UndoHistory.hpp>

namespace hod
{
	// A tab opened from its asset: its first step is what is saved
	TEST(UndoHistory, ResetAsSaved)
	{
		UndoHistory history;
		history.Reset("saved");
		EXPECT_TRUE(history.IsAtSavedStep());
		EXPECT_FALSE(history.CanUndo());

		EXPECT_TRUE(history.Commit("Edit", "edited"));
		EXPECT_FALSE(history.IsAtSavedStep());
		ASSERT_NE(history.Undo(), nullptr);
		EXPECT_TRUE(history.IsAtSavedStep());
	}

	// A tab opened again with its changes (EditorTab::Reopen): none of its steps is what is saved, until it is saved
	TEST(UndoHistory, ResetNotSaved)
	{
		UndoHistory history;
		history.Reset("changes", false);
		EXPECT_FALSE(history.IsAtSavedStep());
		EXPECT_FALSE(history.CanUndo());

		EXPECT_TRUE(history.Commit("Edit", "more changes"));
		EXPECT_FALSE(history.IsAtSavedStep());
		const String* state = history.Undo();
		ASSERT_NE(state, nullptr);
		EXPECT_STREQ(state->CStr(), "changes");
		EXPECT_FALSE(history.IsAtSavedStep()); // Back to its changes: still not saved

		history.MarkSaved();
		EXPECT_TRUE(history.IsAtSavedStep());
		ASSERT_NE(history.Redo(), nullptr);
		EXPECT_FALSE(history.IsAtSavedStep());
	}
}
