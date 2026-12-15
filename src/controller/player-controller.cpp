// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "controller/player-controller.hpp"
#include "obs/player.hpp"
#include "platform/media-probe.hpp"

#include <obs-module.h>

#include <QPointer>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <thread>

namespace cueplayer {

PlayerController::PlayerController(QObject *parent) : QObject(parent) {}

void PlayerController::setPlayer(Player *player)
{
	player_ = player;
	if (player_) {
		connect(player_, &Player::cueEnded, this, &PlayerController::cueEnded);
		connect(player_, &Player::durationKnown, this, &PlayerController::setDuration);
		connect(player_, &Player::pausedChanged, this, &PlayerController::stateChanged);
	}
}

void PlayerController::loadRundown(const Rundown &rundown)
{
	rundown_ = rundown;
	if (player_) {
		player_->reset();
		player_->setTransitionName(rundown_.transition);
	}
	prepareReady();
	probeDurations();
	Q_EMIT stateChanged();
}

void PlayerController::probeDurations()
{
	QVector<QPair<QString, QString>> files; // Cue id, path.
	for (const Cue &c : rundown_.cues)
		if (c.durationMs <= 0 && !c.isImage()) // A picture has no length.
			files.append({c.id, c.path});
	if (files.isEmpty())
		return;
	QPointer<PlayerController> self(this);
	std::thread([self, files] {
		for (const auto &[id, path] : files) {
			const qint64 ms = probe::durationMs(path);
			if (ms <= 0)
				continue;
			QMetaObject::invokeMethod(QCoreApplication::instance(), [self, id = id, ms] {
				if (self)
					self->setDuration(id, ms);
			});
		}
	}).detach();
}

void PlayerController::setDuration(const QString &id, qint64 ms)
{
	Cue *c = rundown_.cue(id);
	if (!c || ms <= 0 || c->durationMs == ms)
		return;
	c->durationMs = ms;
	Q_EMIT stateChanged();
	Q_EMIT configurationChanged();
}

void PlayerController::duplicateCue(const QString &id)
{
	const Cue *c = rundown_.cue(id);
	if (!c)
		return;
	Cue copy = *c;
	copy.id = newCueId();
	rundown_.cues.insert(rundown_.indexOf(id) + 1, copy);
	Q_EMIT stateChanged();
	Q_EMIT configurationChanged();
}

void PlayerController::prepareReady()
{
	if (!player_)
		return;
	// A missing file is not loaded: a deck with it would also show in OBS's Missing Files window
	// as a source of its own.
	if (const Cue *c = rundown_.cue(rundown_.ready); c && QFileInfo::exists(c->path))
		player_->prepare(*c);
}

QStringList PlayerController::missingFiles() const
{
	QStringList files;
	for (const Cue &c : rundown_.cues)
		if (!c.path.isEmpty() && !files.contains(c.path) && !QFileInfo::exists(c.path))
			files.append(c.path);
	return files;
}

void PlayerController::relinkFile(const QString &from, const QString &to)
{
	if (from.isEmpty() || to.isEmpty() || from == to)
		return;
	bool ready = false;
	bool changed = false;
	for (Cue &c : rundown_.cues)
		if (c.path == from) {
			c.path = to;
			c.durationMs = 0;
			changed = true;
			ready |= c.id == rundown_.ready;
		}
	if (!changed)
		return;
	blog(LOG_INFO, "[cue-player] relinked %s", QFileInfo(to).fileName().toUtf8().constData());
	if (ready)
		prepareReady();
	probeDurations();
	Q_EMIT stateChanged();
	Q_EMIT configurationChanged();
}

int PlayerController::relinkCue(const QString &id, const QString &to)
{
	const Cue *cue = rundown_.cue(id);
	if (!cue || to.isEmpty() || !QFileInfo::exists(to))
		return 0;
	const QString from = cue->path;
	int count = 0;
	for (const Cue &c : rundown_.cues)
		count += c.path == from;
	relinkFile(from, to);
	// The others missing, by their name in the same folder.
	const QDir folder = QFileInfo(to).dir();
	for (const QString &missing : missingFiles()) {
		const QString found = folder.filePath(QFileInfo(missing).fileName());
		if (!QFileInfo::exists(found))
			continue;
		for (const Cue &c : rundown_.cues)
			count += c.path == missing;
		relinkFile(missing, found);
	}
	return count;
}

void PlayerController::addFiles(const QStringList &paths)
{
	if (paths.isEmpty())
		return;
	const bool wasReady = !rundown_.ready.isEmpty();
	rundown_.addFiles(paths);
	if (!wasReady)
		prepareReady();
	probeDurations();
	Q_EMIT stateChanged();
	Q_EMIT configurationChanged();
}

void PlayerController::removeCue(const QString &id)
{
	if (id.isEmpty() || id == rundown_.onAir)
		return; // The cue on air stays until it is off air.
	const QString ready = rundown_.ready;
	rundown_.remove(id);
	if (rundown_.ready != ready)
		prepareReady();
	Q_EMIT stateChanged();
	Q_EMIT configurationChanged();
}

void PlayerController::moveCue(const QString &id, int index)
{
	rundown_.move(id, index);
	Q_EMIT stateChanged();
	Q_EMIT configurationChanged();
}

void PlayerController::editCue(const Cue &cue)
{
	Cue *c = rundown_.cue(cue.id);
	if (!c || *c == cue)
		return;
	*c = cue;
	if (player_) {
		if (cue.id == rundown_.onAir)
			player_->updateOnAir(cue);
		else if (cue.id == rundown_.ready)
			prepareReady(); // Not with its file missing, as at any other time.
	}
	Q_EMIT stateChanged();
	Q_EMIT configurationChanged();
}

void PlayerController::editCues(const QStringList &ids, const std::function<void(Cue &)> &change)
{
	for (const QString &id : ids)
		if (const Cue *c = rundown_.cue(id)) {
			Cue edited = *c;
			change(edited);
			editCue(edited);
		}
}

void PlayerController::setTransition(const QString &name)
{
	if (rundown_.transition == name)
		return;
	rundown_.transition = name;
	if (player_)
		player_->setTransitionName(name);
	Q_EMIT stateChanged();
	Q_EMIT configurationChanged();
}

void PlayerController::select(const QString &id)
{
	if (rundown_.indexOf(id) < 0 || rundown_.ready == id)
		return;
	rundown_.ready = id;
	if (id != rundown_.onAir)
		prepareReady();
	Q_EMIT stateChanged();
}

void PlayerController::selectNext()
{
	const QString next = rundown_.after(rundown_.ready);
	if (!next.isEmpty())
		select(next);
}

void PlayerController::selectPrevious()
{
	const QString previous = rundown_.before(rundown_.ready);
	if (!previous.isEmpty())
		select(previous);
}

bool PlayerController::canTake() const
{
	const Cue *ready = rundown_.cue(rundown_.ready);
	return player_ && ready && rundown_.ready != rundown_.onAir && QFileInfo::exists(ready->path);
}

void PlayerController::take()
{
	if (!canTake())
		return;
	const Cue *c = rundown_.cue(rundown_.ready);
	const Cue cue = *c;
	blog(LOG_INFO, "[cue-player] TAKE cue %s (%s)", cue.number.toUtf8().constData(), cue.name.toUtf8().constData());
	player_->take(cue);
	rundown_.onAir = cue.id;
	// As QuickOverlay's TAKE: the next cue becomes ready, and is preloaded.
	if (rundown_.advance) {
		const QString next = rundown_.after(cue.id);
		if (!next.isEmpty()) {
			rundown_.ready = next;
			prepareReady();
		}
	}
	Q_EMIT stateChanged();
}

void PlayerController::clear()
{
	if (rundown_.onAir.isEmpty() || !player_)
		return;
	blog(LOG_INFO, "[cue-player] Clear");
	player_->clear();
	rundown_.onAir.clear();
	Q_EMIT stateChanged();
}

void PlayerController::stop()
{
	if (!player_)
		return;
	player_->stop();
	rundown_.onAir.clear();
	Q_EMIT stateChanged();
}

void PlayerController::togglePause()
{
	if (rundown_.onAir.isEmpty()) {
		take(); // Nothing on air: as TAKE.
		return;
	}
	if (player_)
		player_->togglePause();
	Q_EMIT stateChanged();
}

void PlayerController::restart()
{
	if (!player_ || rundown_.onAir.isEmpty())
		return;
	player_->restart();
	Q_EMIT stateChanged(); // Its time starts again: the others hear of it.
}

PlayerController::Outcome PlayerController::prepareCue(const QString &id)
{
	if (!rundown_.cue(id))
		return Outcome::UnknownId;
	select(id);
	return Outcome::Ok;
}

PlayerController::Outcome PlayerController::takeCue(const QString &id)
{
	if (!id.isEmpty()) {
		const Cue *c = rundown_.cue(id);
		if (!c)
			return Outcome::UnknownId;
		if (id == rundown_.onAir)
			return Outcome::Ok; // On air already: nothing to do.
		// Its file missing: nothing changes, not even the cue ready (the operator's).
		if (!player_ || !QFileInfo::exists(c->path))
			return Outcome::NotAvailable;
		select(id);
	} else if (!rundown_.cue(rundown_.ready)) {
		return Outcome::NotAvailable; // Nothing ready.
	} else if (rundown_.ready == rundown_.onAir) {
		return Outcome::Ok;
	}
	if (!canTake())
		return Outcome::NotAvailable; // Its file is missing.
	take();
	return Outcome::Ok;
}

PlayerController::Outcome PlayerController::setGainOnAir(double db, bool relative)
{
	const Cue *c = rundown_.cue(rundown_.onAir);
	if (!c || c->isImage())
		return Outcome::NotAvailable;
	Cue cue = *c;
	cue.gainDb = qBound(-60.0, relative ? cue.gainDb + db : db, 12.0);
	editCue(cue);
	return Outcome::Ok;
}

PlayerController::Outcome PlayerController::setLoopOnAir(bool loop)
{
	const Cue *c = rundown_.cue(rundown_.onAir);
	if (!c)
		return Outcome::NotAvailable;
	Cue cue = *c;
	if (loop && cue.end != EndAction::Loop) {
		endBeforeLoop_.insert(cue.id, cue.end);
		cue.end = EndAction::Loop;
	} else if (!loop && cue.end == EndAction::Loop) {
		cue.end = endBeforeLoop_.take(cue.id); // EndAction::Stop when it had Loop of its own.
	}
	editCue(cue);
	return Outcome::Ok;
}

integration::OnAirTime PlayerController::onAirTime() const
{
	integration::OnAirTime time;
	time.nowWallMs = QDateTime::currentMSecsSinceEpoch();
	const Cue *c = rundown_.cue(rundown_.onAir);
	if (!c || !player_)
		return time;
	const qint64 elapsed = qMax<qint64>(0, player_->elapsedMs());
	time.playing = !player_->paused();
	time.positionMs = (c->isImage() ? 0 : c->inMs) + elapsed;
	if (c->isImage())
		time.outMs = c->outMs;
	else
		time.outMs = c->outMs > 0 ? c->outMs : c->durationMs;
	return time;
}

void PlayerController::cueEnded(const QString &id)
{
	const Cue *c = rundown_.cue(id);
	if (!c || id != rundown_.onAir || !player_)
		return;
	switch (c->end) {
	case EndAction::Hold:
		player_->hold();
		break;
	case EndAction::Loop:
		player_->restart();
		break;
	case EndAction::Next: {
		const QString next = rundown_.after(id);
		if (next.isEmpty()) {
			clear();
		} else {
			rundown_.ready = next;
			if (canTake())
				take();
			else
				clear(); // Its file missing: off air, as Stop, with the next one ready (red).
		}
		break;
	}
	case EndAction::Stop:
		clear();
		break;
	}
	Q_EMIT stateChanged();
}

} // namespace cueplayer
