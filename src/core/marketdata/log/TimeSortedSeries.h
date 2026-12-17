#pragma once

#include <QtGlobal>
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

//Решил попробывать concept requires тип подходит если у него есть поле timestamp приводимое к qint64
template<typename T>
concept  Timestamped = requires(const T & item)
{
	{ item.timestamp } -> std::convertible_to<qint64>;
};

template<Timestamped T, typename SameItem = std::equal_to<T>>
requires std::predicate<SameItem, const T&, const T&>
class TimeSortedSeries
{
public:
	using const_iterator = typename std::vector<T>::const_iterator;
	[[nodiscard]] bool empty()const noexcept { return m_items.empty(); }
	[[nodiscard]] std::size_t size() const noexcept { return m_items.size(); }
	void clear() noexcept { m_items.clear(); }

	// true: добавлено; false: такой элемент уже есть
	bool add(T item)
	{
		// std::equal_range находит границы группы с тем же timestamp, что у item.
		// earlier(a, b) проверяет, меньше ли a.timestamp, чем b.timestamp.
		//
		// Пример: в векторе 10 элементов, у нового item timestamp == 200.
		//
		// timestamp        |   50  |  100  |  150  |  200  |  200  |  200  |  200  |  250  |  300  |  350  |
		// timestamp < 200  | true  | true  | true  | false | false | false | false | false | false | false |
		// 200 < timestamp  | false | false | false | false | false | false | false | true  | true  | true  |
		//                                          ^                               ^
		//                                        first                           second
		//
		// first  - первый элемент, для которого timestamp < 200 даёт false.
		// second - первый элемент, для которого 200 < timestamp даёт true.
		// Если справа нет большего элемента, second указывает на end().
		//
		// В диапазон [first, second) входят четыре элемента с timestamp == 200.
		// Элемент 250 стоит на правой границе и в диапазон не входит.
		const auto sameTime = std::equal_range(m_items.begin(), m_items.end(), item, earlier);

		const bool duplicate = std::any_of(sameTime.first, sameTime.second, [&](const T& existing)
			{
				return m_same(existing, item);
			});
		if (duplicate)
		{
			return false;
		}
		m_items.insert(sameTime.second, std::move(item));
		return true;
	}
	// Заменить всё содержимое (например, историей из файла)
	void assign(std::vector<T> items)
	{
		std::stable_sort(items.begin(), items.end(), earlier);
		m_items.clear();
		m_items.reserve(items.size());
		for (T& item : items)
		{
			add(std::move(item));
		}
	}
	// Элементы с from <= timestamp <= to
	[[nodiscard]] std::pair<const_iterator, const_iterator> between(qint64 from, qint64 to)const
	{
		const auto first = std::lower_bound(m_items.cbegin(), m_items.cend(), from,
			[](const T& item, qint64 time) { return item.timestamp < time; });
		const auto last = std::upper_bound(first, m_items.cend(), to,
			[](qint64 time, const T& item) { return time < item.timestamp; });
		return { first, last };
	}
private:
	static bool earlier(const T& a, const T& b) { return  a.timestamp < b.timestamp; }

	std::vector<T> m_items;
	SameItem m_same{};
};
