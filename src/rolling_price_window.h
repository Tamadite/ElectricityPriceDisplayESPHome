#pragma once

#include <cmath>
#include <ctime>

class RollingPriceWindow {
public:
	struct Slot {
		time_t start = 0;
		time_t end = 0;
	};

	using LocalTime = bool (*)(time_t, tm &);

	explicit RollingPriceWindow(LocalTime local_time = system_local_time) : local_time_(local_time) {}

	bool build(time_t now) {
		for (auto &slot : slots_)
			slot = Slot{};
		tm current{};
		if (!local_time_(now, current))
			return false;
		current_hour_ = current.tm_hour;
		now_ = now;
		time_t start = now - current.tm_min * 60 - current.tm_sec;
		tm previous{};
		while (local_time_(start - 3600, previous) && same_hour(previous, current))
			start -= 3600;

		for (time_t instant = start; instant < start + 26 * 3600; instant += 900) {
			tm local{};
			if (!local_time_(instant, local))
				return false;
			int day = day_offset(current, local);
			int index = day * 24 + local.tm_hour - current_hour_;
			if (day < 0 || day > 1 || index < 0 || index >= 24)
				continue;
			Slot &slot = slots_[index];
			if (slot.end == 0)
				slot.start = instant;
			slot.end = instant + 900;
		}
		return true;
	}

	bool clip(int index, time_t start, time_t end, double &left, double &right) const {
		if (index < 0 || index >= 24 || slots_[index].end <= slots_[index].start)
			return false;
		const Slot &slot = slots_[index];
		if (start < slot.start) start = slot.start;
		if (start < now_) start = now_;
		if (end > slot.end) end = slot.end;
		if (end <= start) return false;
		double duration = static_cast<double>(slot.end - slot.start);
		left = index + static_cast<double>(start - slot.start) / duration;
		right = index + static_cast<double>(end - slot.start) / duration;
		return true;
	}

	const Slot &slot(int index) const { return slots_[index]; }
	int current_hour() const { return current_hour_; }
	double current_position() const {
		const Slot &first = slots_[0];
		if (first.end <= first.start) return 0;
		return static_cast<double>(now_ - first.start) / static_cast<double>(first.end - first.start);
	}

private:
	static bool system_local_time(time_t instant, tm &result) {
		tm *local = std::localtime(&instant);
		if (local == nullptr) return false;
		result = *local;
		return true;
	}

	static bool same_hour(const tm &left, const tm &right) {
		return left.tm_year == right.tm_year && left.tm_yday == right.tm_yday && left.tm_hour == right.tm_hour;
	}

	static int day_offset(const tm &current, const tm &local) {
		if (current.tm_year == local.tm_year)
			return local.tm_yday - current.tm_yday;
		if (local.tm_year == current.tm_year + 1 && local.tm_yday == 0 && current.tm_yday >= 364)
			return 1;
		return -1;
	}

	Slot slots_[24]{};
	LocalTime local_time_;
	time_t now_ = 0;
	int current_hour_ = 0;
};

class RollingPriceScale {
public:
	void add(double price) {
		if (!std::isfinite(price)) return;
		if (!has_prices_) {
			minimum_ = price < 0 ? price : 0;
			maximum_ = price > 0 ? price : 0;
			has_prices_ = true;
		} else {
			if (price < minimum_) minimum_ = price;
			if (price > maximum_) maximum_ = price;
		}
	}

	void finish() {
		if (!has_prices_ || maximum_ <= minimum_) {
			minimum_ = 0;
			maximum_ = 1;
		}
		double raw_step = (maximum_ - minimum_) / 4;
		double magnitude = std::pow(10.0, std::floor(std::log10(raw_step)));
		double fraction = raw_step / magnitude;
		step_ = (fraction <= 1 ? 1 : fraction <= 2 ? 2 : fraction <= 5 ? 5 : 10) * magnitude;
		minimum_ = std::floor(minimum_ / step_) * step_;
		maximum_ = std::ceil(maximum_ / step_) * step_;
	}

	double minimum() const { return minimum_; }
	double maximum() const { return maximum_; }
	double step() const { return step_; }

private:
	double minimum_ = 0;
	double maximum_ = 0;
	double step_ = 1;
	bool has_prices_ = false;
};