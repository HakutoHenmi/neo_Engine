// CommandHistory.cpp
// コマンドの実行と、取り消し・やり直しの履歴の出し入れ。
#include "CommandHistory.h"

namespace Engine {

void FunctionCommand::Execute() {
	if (redo_)
		redo_();
}

void FunctionCommand::Undo() {
	if (undo_)
		undo_();
}

void CommandHistory::Execute(std::unique_ptr<ICommand> command) {
	if (!command)
		return;
	command->Execute();
	Record(std::move(command));
}

void CommandHistory::Record(std::unique_ptr<ICommand> command) {
	if (!command)
		return;
	undo_.push_back(std::move(command));
	while (undo_.size() > maxDepth_)
		undo_.pop_front();
	redo_.clear();
}

bool CommandHistory::Undo() {
	if (undo_.empty())
		return false;
	auto command = std::move(undo_.back());
	undo_.pop_back();
	command->Undo();
	redo_.push_back(std::move(command));
	return true;
}

bool CommandHistory::Redo() {
	if (redo_.empty())
		return false;
	auto command = std::move(redo_.back());
	redo_.pop_back();
	command->Execute();
	undo_.push_back(std::move(command));
	return true;
}

void CommandHistory::Clear() {
	undo_.clear();
	redo_.clear();
}

} // namespace Engine
