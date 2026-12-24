#include "ical.hpp"

#include <algorithm>
#include <charconv>
#include <optional>
#include <system_error>
#include <utility>

namespace ical {
namespace detail {

// One line of the file: NAME;PARAMETER=...:VALUE.
struct property {
  std::string_view name;
  std::string_view value;
  std::string_view zone;  // TZID
  bool is_cut    = false;  // the line was longer than its room
  bool is_ranged = false;  // RANGE: it speaks of the later entries too
};

namespace {

using namespace std::string_view_literals;
using std::chrono::days;
using std::chrono::seconds;

std::uint32_t hash(std::string_view of) {  // FNV-1a; never 0, which stands for none
  constexpr std::uint32_t start = 2'166'136'261, prime = 16'777'619;
  std::uint32_t h = start;
  for (const char c : of) h = (h ^ static_cast<std::uint8_t>(c)) * prime;
  return h == 0 ? 1 : h;
}

// All of `digits` as a number.
std::optional<int> number(std::string_view digits) {
  if (digits.starts_with('+')) digits.remove_prefix(1);
  int read         = 0;
  const char* last = digits.data() + digits.size();
  const auto [end, wrong] = std::from_chars(digits.data(), last, read);
  if (digits.empty() || wrong != std::errc{} || end != last) return std::nullopt;
  return read;
}

// What stands before `mark`, which is taken off `rest` with it.
std::string_view next(std::string_view& rest, char mark) {
  const std::size_t at = rest.find(mark);
  const std::string_view out = rest.substr(0, at);
  rest = at == rest.npos ? std::string_view{} : rest.substr(at + 1);
  return out;
}

// The place of `mark` outside of quotes.
std::size_t unquoted(std::string_view in, std::string_view marks) {
  bool quoted = false;
  for (std::size_t i = 0; i < in.size(); ++i) {
    if (in[i] == '"') quoted = !quoted;
    else if (!quoted && marks.contains(in[i])) return i;
  }
  return in.npos;
}

void take_parameter(property& p, std::string_view one) {
  const std::string_view name = next(one, '=');
  if (one.size() >= 2 && one.front() == '"' && one.back() == '"') one = one.substr(1, one.size() - 2);
  if (name == "TZID"sv) p.zone = one;
  if (name == "RANGE"sv) p.is_ranged = true;
}

property split(std::string_view line) {
  const std::size_t colon = unquoted(line, ":");
  if (colon == line.npos) return {};
  property p{.name = {}, .value = line.substr(colon + 1), .zone = {}};
  std::string_view head = line.substr(0, colon);
  p.name = head.substr(0, unquoted(head, ";"));
  head.remove_prefix(p.name.size());
  while (!head.empty()) {
    head.remove_prefix(1);
    const std::size_t end = std::min(unquoted(head, ";"), head.size());
    take_parameter(p, head.substr(0, end));
    head.remove_prefix(end);
  }
  return p;
}

// The two digits at `at`, nothing when they are none or more than `most`.
std::optional<int> two_digits(std::string_view in, std::size_t at, int most) {
  const auto read = number(in.substr(at, 2));
  return read && *read >= 0 && *read <= most ? read : std::nullopt;
}

constexpr int last_hour = 23, last_minute = 59, last_second = 60;  // a leap second is the 60th

// YYYYMMDD
std::optional<local_days> date(std::string_view in) {
  if (in.size() != 8) return std::nullopt;
  const auto y = number(in.substr(0, 4));
  const auto m = two_digits(in, 4, 12), d = two_digits(in, 6, 31);
  if (!y || !m || !d) return std::nullopt;
  const std::chrono::year_month_day day{std::chrono::year{*y}, std::chrono::month{static_cast<unsigned>(*m)},
                                        std::chrono::day{static_cast<unsigned>(*d)}};
  if (!day.ok()) return std::nullopt;
  return local_days{day};
}

// HHMMSS
std::optional<seconds> time_of_day(std::string_view in) {
  if (in.size() != 6) return std::nullopt;
  const auto h = two_digits(in, 0, last_hour), m = two_digits(in, 2, last_minute), s = two_digits(in, 4, last_second);
  if (!h || !m || !s) return std::nullopt;
  return std::chrono::hours{*h} + std::chrono::minutes{*m} + seconds{*s};
}

// YYYYMMDD, or YYYYMMDDTHHMMSS with a Z for the universal time.
moment time(std::string_view in, std::string_view zone) {
  const auto day = date(in.substr(0, 8));
  if (!day) return {};
  if (in.size() == 8) return {.is = moment::kind::date, .at = *day};
  const bool universal = in.ends_with('Z');
  if (universal) in.remove_suffix(1);
  const auto of_day = in[8] == 'T' ? time_of_day(in.substr(9)) : std::nullopt;
  if (!of_day) return {};
  if (universal) return {.is = moment::kind::universal, .at = *day + *of_day};
  return {.is = moment::kind::wall, .at = *day + *of_day, .zone = zone.empty() ? 0 : hash(zone)};
}

// +HHMM or -HHMMSS
std::optional<seconds> ahead(std::string_view in) {
  if (in.size() != 5 && in.size() != 7) return std::nullopt;
  const auto h = two_digits(in, 1, last_hour), m = two_digits(in, 3, last_minute);
  if (!h || !m) return std::nullopt;
  const seconds off = std::chrono::hours{*h} + std::chrono::minutes{*m};
  return in[0] == '-' ? -off : off;
}

std::optional<seconds> of_unit(char unit, bool in_time) {
  switch (unit) {
    case 'W': return std::chrono::weeks{1};
    case 'D': return days{1};
    case 'H': return std::chrono::hours{1};
    case 'M': return in_time ? std::optional<seconds>{std::chrono::minutes{1}} : std::nullopt;
    case 'S': return seconds{1};
    default: return std::nullopt;
  }
}

constexpr seconds longest_entry = days{366};

// P1DT2H30M
std::optional<seconds> duration(std::string_view in) {
  if (in.starts_with('+')) in.remove_prefix(1);
  if (!in.starts_with('P')) return std::nullopt;
  in.remove_prefix(1);
  seconds all{};
  bool in_time = false;
  while (!in.empty()) {
    if (in.front() == 'T') {
      in_time = true;
      in.remove_prefix(1);
      continue;
    }
    const std::size_t digits = std::min(in.find_first_not_of("0123456789"), in.size());
    const auto count = number(in.substr(0, digits));
    const auto unit  = digits < in.size() ? of_unit(in[digits], in_time) : std::nullopt;
    if (!count || !unit) return std::nullopt;
    all += std::min<std::int64_t>(*count, longest_entry.count()) * *unit;
    in.remove_prefix(digits + 1);
  }
  return std::min(all, longest_entry);
}

// Whether `c` goes on with the character that began before it.
bool goes_on(char c) { return (static_cast<std::uint8_t>(c) & 0xC0) == 0x80; }

// Takes the next character off `in`, with its escape undone and a line break as a blank.
char next_character(std::string_view& in) {
  char c = in.front();
  in.remove_prefix(1);
  if (c == '\\' && !in.empty()) {
    c = in.front();
    in.remove_prefix(1);
    if (c == 'n' || c == 'N') return ' ';
  }
  return static_cast<std::uint8_t>(c) < ' ' ? ' ' : c;
}

// Takes back what `out` holds of the character that `next` goes on with.
void drop_a_cut_character(text& out, std::size_t& to, char next) {
  while (to > 0 && goes_on(next)) next = std::exchange(out[--to], '\0');
}

// The text with its escapes undone and its line breaks as blanks, cut at a whole character.
text plain(std::string_view in) {
  text out{};
  std::size_t to = 0;
  while (!in.empty()) {
    const char c = next_character(in);
    if (to + 1 == out.size()) {
      drop_a_cut_character(out, to, c);
      break;
    }
    out[to++] = c;
  }
  return out;
}

// --- rules ---------------------------------------------------------------------------------------

std::optional<std::uint8_t> weekday_named(std::string_view name) {
  constexpr std::array names{"SU"sv, "MO"sv, "TU"sv, "WE"sv, "TH"sv, "FR"sv, "SA"sv};
  const auto at = std::ranges::find(names, name);
  if (at == names.end()) return std::nullopt;
  return static_cast<std::uint8_t>(at - names.begin());
}

// MO, or 2MO for the second of a month, or -1MO for its last.
std::optional<rule::weekday> weekday_of_a_month(std::string_view in) {
  constexpr int most = 5;  // of one weekday in a month
  if (in.size() < 2) return std::nullopt;
  const auto day = weekday_named(in.substr(in.size() - 2));
  in.remove_suffix(2);
  const auto nth = in.empty() ? std::optional{0} : number(in);
  if (!day || !nth || *nth < -most || *nth > most) return std::nullopt;
  return rule::weekday{.nth = static_cast<std::int8_t>(*nth), .day = *day};
}

bool take_weekdays(rule& r, std::string_view list) {
  while (!list.empty()) {
    const auto one = weekday_of_a_month(next(list, ','));
    if (!one || r.weekday_count == r.weekdays.size()) return false;
    r.weekdays[r.weekday_count++] = *one;
  }
  return true;
}

bool take_month_days(rule& r, std::string_view list) {
  while (!list.empty()) {
    const auto day = number(next(list, ','));
    if (!day || *day == 0 || *day < -31 || *day > 31 || r.month_day_count == r.month_days.size()) return false;
    r.month_days[r.month_day_count++] = static_cast<std::int8_t>(*day);
  }
  return true;
}

bool take_months(rule& r, std::string_view list) {
  while (!list.empty()) {
    const auto month = number(next(list, ','));
    if (!month || *month < 1 || *month > 12) return false;
    r.months = static_cast<std::uint16_t>(r.months | 1U << (*month - 1));
  }
  return true;
}

bool take_every(rule& r, std::string_view value) {
  using enum rule::every;
  constexpr std::array<std::pair<std::string_view, rule::every>, 4> known{
    {{"DAILY", day}, {"WEEKLY", week}, {"MONTHLY", month}, {"YEARLY", year}}};
  const auto at = std::ranges::find(known, value, [](const auto& k) { return k.first; });
  if (at == known.end()) return false;
  r.freq = at->second;
  return true;
}

bool take_count(int& into, std::string_view value) {
  const auto read = number(value);
  if (!read || *read < 1) return false;
  into = *read;
  return true;
}

bool take_rule_part(rule& r, std::string_view name, std::string_view value) {
  if (name == "FREQ"sv) return take_every(r, value);
  if (name == "INTERVAL"sv) return take_count(r.interval, value);
  if (name == "COUNT"sv) return take_count(r.count, value);
  if (name == "BYDAY"sv) return take_weekdays(r, value);
  if (name == "BYMONTHDAY"sv) return take_month_days(r, value);
  if (name == "BYMONTH"sv) return take_months(r, value);
  return false;
}

bool take_rare_part(rule& r, moment& until, std::string_view name, std::string_view value) {
  if (name == "UNTIL"sv) {
    until = time(value, {});
    return until.is != moment::kind::none;
  }
  if (name == "WKST"sv) {
    const auto day = weekday_named(value);
    r.week_from    = day.value_or(1);
    return day.has_value();
  }
  if (name == "BYSETPOS"sv) {
    r.position = number(value).value_or(0);
    return r.position != 0;
  }
  return false;
}

// What this reader follows. The others are rare: a place in a set of days or weeks, and the nth weekday of a year.
bool is_followed(const rule& r) {
  const bool has_a_place = r.position != 0 || std::ranges::any_of(std::span{r.weekdays}.first(r.weekday_count),
                                                                  [](const rule::weekday& w) { return w.nth != 0; });
  const bool of_months = r.freq == rule::every::month || (r.freq == rule::every::year && r.months != 0);
  return r.freq != rule::every::none && (of_months || !has_a_place);
}

// False for a rule with a part that is not known.
bool take_rule(rule& r, moment& until, std::string_view value) {
  while (!value.empty()) {
    std::string_view part       = next(value, ';');
    const std::string_view name = next(part, '=');
    if (!take_rule_part(r, name, part) && !take_rare_part(r, until, name, part)) return false;
  }
  return is_followed(r);
}

using std::chrono::year_month_day;

int days_of_month(const year_month_day& d) {
  return static_cast<int>(static_cast<unsigned>((d.year() / d.month() / std::chrono::last).day()));
}
int day_of(const year_month_day& d) { return static_cast<int>(static_cast<unsigned>(d.day())); }
int month_number(const year_month_day& d) {
  return static_cast<int>(d.year()) * 12 + static_cast<int>(static_cast<unsigned>(d.month())) - 1;
}

bool is_month_day(const rule& r, const year_month_day& d) {
  const int day = day_of(d), last = days_of_month(d);
  return std::ranges::any_of(std::span{r.month_days}.first(r.month_day_count),
                             [&](int m) { return m > 0 ? m == day : last + 1 + m == day; });
}

bool is_weekday(const rule& r, const year_month_day& d) {
  const unsigned weekday = std::chrono::weekday{local_days{d}}.c_encoding();
  const int nth = (day_of(d) - 1) / 7 + 1, from_the_end = -((days_of_month(d) - day_of(d)) / 7 + 1);
  return std::ranges::any_of(std::span{r.weekdays}.first(r.weekday_count), [&](const rule::weekday& w) {
    return w.day == weekday && (w.nth == 0 || w.nth == nth || w.nth == from_the_end);
  });
}

bool is_in_its_months(const rule& r, const year_month_day& d) {
  return r.months == 0 || (r.months >> (static_cast<unsigned>(d.month()) - 1) & 1U) != 0;
}

// The lists of a rule, each of which restricts the days.
bool is_in_its_lists(const rule& r, const year_month_day& d) {
  return is_in_its_months(r, d) && (r.month_day_count == 0 || is_month_day(r, d)) &&
         (r.weekday_count == 0 || is_weekday(r, d));
}

bool has_day_lists(const rule& r) { return r.month_day_count != 0 || r.weekday_count != 0; }

bool in_week(const rule& r, local_days start, local_days day) {
  const auto week_of = [&](local_days d) {
    const unsigned since = (std::chrono::weekday{d}.c_encoding() + 7 - r.week_from) % 7;
    return d - days{since};
  };
  if ((week_of(day) - week_of(start)).count() / 7 % r.interval != 0) return false;
  return has_day_lists(r) || std::chrono::weekday{day} == std::chrono::weekday{start};
}

// Where `d` stands among the days of its month that the lists take, from the start and from the end.
bool is_at_its_position(const rule& r, const year_month_day& d) {
  if (r.position == 0) return true;
  int before = 0, after = 0;
  for (int day = 1; day <= days_of_month(d); ++day) {
    const year_month_day other = d.year() / d.month() / std::chrono::day{static_cast<unsigned>(day)};
    if (!is_in_its_lists(r, other)) continue;
    before += day < day_of(d);
    after += day > day_of(d);
  }
  return r.position > 0 ? before + 1 == r.position : -(after + 1) == r.position;
}

bool in_month(const rule& r, const year_month_day& start, const year_month_day& d) {
  if ((month_number(d) - month_number(start)) % r.interval != 0) return false;
  return (has_day_lists(r) || d.day() == start.day()) && is_at_its_position(r, d);
}

bool in_year(const rule& r, const year_month_day& start, const year_month_day& d) {
  if ((static_cast<int>(d.year()) - static_cast<int>(start.year())) % r.interval != 0) return false;
  if (has_day_lists(r)) return is_at_its_position(r, d);
  return d.day() == start.day() && (r.months != 0 || d.month() == start.month());
}

// Whether the rule of an entry that began on the day `start` gives one on `day`. Its first day is always one.
bool falls_on(const rule& r, local_days start, local_days day) {
  if (day <= start) return day == start;
  const year_month_day first{start}, d{day};
  if (!is_in_its_lists(r, d)) return false;
  switch (r.freq) {
    case rule::every::none: return false;
    case rule::every::day: return (day - start).count() % r.interval == 0;
    case rule::every::week: return in_week(r, start, day);
    case rule::every::month: return in_month(r, first, d);
    case rule::every::year: return in_year(r, first, d);
  }
  return false;
}

local_days day_of(local_seconds at) { return std::chrono::floor<days>(at); }

// How far around the days that are read a time is still kept: a zone moves it by a day, and an entry of a week
// that an exception takes away began that long before.
constexpr days near_before{8};
constexpr days near_after{2};
// The changes of a clock are looked for this far back: the newest one lies less than a year ago.
constexpr days a_year_and_more{400};
// The longest way a rule with a count is followed: a hundred years.
constexpr int longest_way = 36'600;

// What it takes to ask a rule about one day: a position counts through the days of the month.
constexpr int longest_month = 31;
int steps_a_day(const rule& r) { return r.position == 0 ? 1 : longest_month; }

}  // namespace
}  // namespace detail

using namespace detail;

// --- the lines -----------------------------------------------------------------------------------

void reader::take(std::string_view piece) {
  for (const char c : piece) {
    if (std::exchange(line_ended_, false)) {
      if (c == ' ' || c == '\t') continue;  // the last line goes on after this blank
      end_of_line();
    }
    put_in_the_line(c);
  }
}

void reader::put_in_the_line(char c) {
  if (c == '\n') line_ended_ = true;
  else if (c == '\r') return;
  else if (line_bytes_ < line_.size()) line_[line_bytes_++] = c;
  else line_cut_ = true;
}

void reader::end_of_line() {
  line({line_.data(), line_bytes_});
  line_bytes_ = 0;
  line_cut_   = false;
}

void reader::line(std::string_view whole) {
  property p = split(whole);
  p.is_cut   = line_cut_;
  if (p.name == "BEGIN"sv) return begins(p.value);
  if (p.name == "END"sv) return ends(p.value);
  if (inside_ > 0) return;
  if (in_ == part::event) of_event(p);
  if (in_ == part::change) of_change(p);
  if (in_ == part::zone && p.name == "TZID"sv) zones_[zone_count_].name = hash(p.value);
}

void reader::begins(std::string_view what) {
  if (in_ == part::zone) return begins_in_the_zone(what);
  if (in_ != part::outside) {
    ++inside_;
    return;
  }
  if (what == "VCALENDAR"sv) return;
  if (what == "VEVENT"sv) {
    in_    = part::event;
    event_ = {};
  } else if (what == "VTIMEZONE"sv && zone_count_ < zones_.size()) {
    in_                 = part::zone;
    zones_[zone_count_] = {};
  } else
    in_ = part::other;
}

void reader::begins_in_the_zone(std::string_view what) {
  if (what == "STANDARD"sv || what == "DAYLIGHT"sv) {
    in_     = part::change;
    change_ = {};
  } else
    ++inside_;
}

void reader::ends(std::string_view what) {
  if (inside_ > 0) {
    --inside_;
    return;
  }
  switch (in_) {
    case part::outside: result_.complete = result_.complete || what == "VCALENDAR"sv; return;
    case part::event: add_event(); break;
    case part::zone: ++zone_count_; break;
    case part::change:
      add_change();
      in_ = part::zone;
      return;
    case part::other: break;
  }
  in_ = part::outside;
}

// --- the clock of a zone -------------------------------------------------------------------------

void reader::of_change(const property& p) {
  if (p.name == "DTSTART"sv) change_.from = time(p.value, {});
  if (p.name == "TZOFFSETTO"sv) change_.ahead = ahead(p.value).value_or(std::chrono::seconds{});
  if (p.name == "RRULE"sv && !take_rule(change_.repeats, change_.until, p.value)) change_.repeats = {};
}

void reader::add_change() {
  if (change_.from.is == moment::kind::none) return;
  note_change(change_.from.at, change_.ahead);
  const local_days start = detail::day_of(change_.from.at);
  const auto at_time     = change_.from.at - start;
  if (change_.repeats.freq == rule::every::none) return;
  const local_days last  = days_.first + days{days_.count} + near_after;
  const local_days first = std::max(start, days_.first - a_year_and_more);
  if (!may_walk(change_.repeats, first, last + days{1})) return;
  for (local_days day = first; day <= last; day += days{1}) {
    steps_left_ -= steps_a_day(change_.repeats);
    // The end of a rule is universal and the change is not: a day between the two is no change of any zone.
    if (change_.until.is != moment::kind::none && day > detail::day_of(change_.until.at) + days{1}) return;
    if (falls_on(change_.repeats, start, day)) note_change(day + at_time, change_.ahead);
  }
}

// Keeps the newest changes that are not after the days that are read.
void reader::note_change(local_seconds at, std::chrono::seconds ahead) {
  auto& changes = zones_[zone_count_].changes;
  if (at > end_second() + near_after) return;
  const auto place = std::ranges::find_if(changes, [&](const zone::change& c) { return c.at <= at; });
  if (place == changes.end() || place->at == at) return;
  std::ranges::move_backward(place, changes.end() - 1, changes.end());
  *place = {.at = at, .ahead = ahead};
}

namespace {

// The change that a clock of the zone has passed when it says `at`, or nothing for a time before the known ones.
const zone::change* change_at(const zone& of, local_seconds at) {
  const auto change = std::ranges::find_if(of.changes, [at](const zone::change& c) { return c.at <= at; });
  return change == of.changes.end() || change->at == local_seconds::min() ? nullptr : &*change;
}

// How far the zone's clock is ahead at a universal time. A change is written in the time before it, so its
// moment follows from the offset of the change before.
std::optional<std::chrono::seconds> ahead_in(const zone& of, local_seconds universal) {
  for (std::size_t i = 0; i < of.changes.size() && of.changes[i].at != local_seconds::min(); ++i) {
    const bool has_before = i + 1 < of.changes.size() && of.changes[i + 1].at != local_seconds::min();
    const auto before     = has_before ? of.changes[i + 1].ahead : of.changes[i].ahead;
    if (of.changes[i].at - before <= universal) return of.changes[i].ahead;
  }
  return std::nullopt;
}

}  // namespace

const zone* reader::my_zone() const {
  const auto known = known_zones();
  const auto mine  = std::ranges::find_if(known, [this](const zone& z) {
    const auto* const change = change_at(z, days_.now);
    return change != nullptr && change->ahead == days_.ahead;
  });
  return mine == known.end() ? nullptr : &*mine;
}

local_seconds reader::on_my_wall(moment m) const {
  const zone* const mine = my_zone();
  if (m.is != moment::kind::universal) {
    const auto of = std::ranges::find(known_zones(), m.zone, &zone::name);
    // One with no zone, or a zone the file does not explain, is taken for the wearer's own time.
    if (m.zone == 0 || of == known_zones().end() || &*of == mine) return m.at;
    const auto* const change = change_at(*of, m.at);
    if (change == nullptr) return m.at;
    m.at -= change->ahead;
  }
  return m.at + (mine == nullptr ? std::nullopt : ahead_in(*mine, m.at)).value_or(days_.ahead);
}

bool reader::is_near(local_seconds at) const {
  return at >= first_second() - near_before && at < end_second() + near_after;
}

// --- the entries ---------------------------------------------------------------------------------

namespace {

void take_time(event& e, const property& p) {
  moment* const into = p.name == "DTSTART"sv         ? &e.from
                       : p.name == "DTEND"sv         ? &e.to
                       : p.name == "RECURRENCE-ID"sv ? &e.replaces
                                                     : nullptr;
  if (into == nullptr) return;
  *into     = time(p.value, p.zone);
  e.unknown = e.unknown || into->is == moment::kind::none || p.is_ranged;
}

void take_rhythm(event& e, const property& p) {
  if (p.name == "RRULE"sv) e.unknown = e.unknown || p.is_cut || !take_rule(e.repeats, e.until, p.value);
  if (p.name == "RDATE"sv) e.unknown = true;
  if (p.name == "DURATION"sv) {
    const auto read = duration(p.value);
    e.lasts         = read.value_or(std::chrono::seconds{});
    e.unknown       = e.unknown || !read;
  }
}

}  // namespace

void reader::of_event(const property& p) {
  if (p.name == "UID"sv) event_.uid = hash(p.value);
  if (p.name == "SUMMARY"sv) event_.title = plain(p.value);
  if (p.name == "LOCATION"sv) event_.place = plain(p.value);
  if (p.name == "STATUS"sv) event_.cancelled = p.value == "CANCELLED"sv;
  if (p.name == "EXDATE"sv) add_exceptions(p);
  take_time(event_, p);
  take_rhythm(event_, p);
}

void reader::add_exceptions(const property& p) {
  event_.unknown = event_.unknown || p.is_cut;
  std::string_view list = p.value;
  while (!list.empty()) {
    const moment one = time(next(list, ','), p.zone);
    if (one.is == moment::kind::none) event_.unknown = true;
    else if (const local_seconds at = on_my_wall(one); !is_near(at)) continue;
    else if (event_.except_count == event_.except.size()) event_.unknown = true;
    else event_.except[event_.except_count++] = at;
  }
}

// How long the entry is: by its end, by what it says, or by the rule for one that says neither.
namespace {
std::chrono::seconds length(const event& e, local_seconds from, local_seconds to) {
  if (e.to.is != moment::kind::none) return std::clamp<std::chrono::seconds>(to - from, {}, longest_entry);
  if (e.lasts.count() >= 0) return e.lasts;
  return e.from.is == moment::kind::date ? std::chrono::seconds{days{1}} : std::chrono::seconds{};
}
}  // namespace

// Whether an entry that cannot be read may lie on the days that are asked for.
bool reader::may_be_seen() const {
  if (event_.from.is == moment::kind::none) return true;
  const bool repeats = event_.repeats.freq != rule::every::none || event_.unknown;
  const auto ended   = event_.until.is != moment::kind::none && event_.until.at < first_second() - near_before;
  return event_.from.at < end_second() + near_after && !ended && (repeats || event_.from.at >= first_second() - near_before);
}

void reader::add_event() {
  replace();
  if (event_.cancelled) return;
  if (event_.unknown || event_.from.is == moment::kind::none) {
    result_.not_read += may_be_seen();
    return;
  }
  const local_seconds from         = on_my_wall(event_.from);
  const std::chrono::seconds lasts = length(event_, from, on_my_wall(event_.to));
  if (event_.repeats.freq == rule::every::none) put(from, from + lasts);
  else if (event_.repeats.count > 0) add_counted(lasts);
  else add_repeats(lasts);
}

void reader::replace() {
  if (event_.replaces.is == moment::kind::none) return;
  const local_seconds at = on_my_wall(event_.replaces);
  if (!is_near(at)) return;
  if (replaced_count_ == replaced_.size()) ++result_.not_read;
  else replaced_[replaced_count_++] = {.uid = event_.uid, .from = at};
}

bool reader::is_past_its_end(local_seconds from) const {
  moment m = event_.from;
  m.at     = from;
  if (event_.until.is == moment::kind::none) return false;
  if (event_.until.is == moment::kind::date) return detail::day_of(from) > detail::day_of(event_.until.at);
  return on_my_wall(m) > on_my_wall(event_.until);
}

// The entry the rule gives on `day`, a day of the zone it was written in.
void reader::add_on(local_days day, std::chrono::seconds lasts) {
  moment m = event_.from;
  m.at     = day + (event_.from.at - detail::day_of(event_.from.at));
  if (is_past_its_end(m.at)) return;
  const local_seconds from = on_my_wall(m);
  if (std::ranges::contains(std::span{event_.except}.first(event_.except_count), from)) return;
  put(from, from + lasts);
}

// Whether the steps that are left take a rule over the days from `from` to before `to`. One that they do not take is
// counted as not read.
bool reader::may_walk(const rule& r, local_days from, local_days to) {
  if (from >= to) return false;
  const auto way = (to - from).count();
  if (way <= longest_way && way * steps_a_day(r) <= steps_left_) return true;
  ++result_.not_read;
  return false;
}

void reader::add_repeats(std::chrono::seconds lasts) {
  const local_days start = detail::day_of(event_.from.at);
  const local_days first = days_.first - near_after - std::chrono::ceil<days>(lasts);
  const local_days end   = days_.first + days{days_.count} + near_after;
  if (!may_walk(event_.repeats, std::max(start, first), end)) return;
  for (local_days day = std::max(start, first); day < end; day += days{1}) {
    steps_left_ -= steps_a_day(event_.repeats);
    if (falls_on(event_.repeats, start, day)) add_on(day, lasts);
  }
}

// A rule with a count is followed from its first day: the days before the ones that are read count too.
void reader::add_counted(std::chrono::seconds lasts) {
  const local_days start = detail::day_of(event_.from.at);
  const local_days first = days_.first - near_after - std::chrono::ceil<days>(lasts);
  const local_days end   = days_.first + days{days_.count} + near_after;
  if (!may_walk(event_.repeats, start, end)) return;
  int given = 0;
  for (local_days day = start; day < end && given < event_.repeats.count; day += days{1}) {
    steps_left_ -= steps_a_day(event_.repeats);
    if (!falls_on(event_.repeats, start, day)) continue;
    ++given;
    if (day >= first) add_on(day, lasts);
  }
}

void reader::put(local_seconds from, local_seconds to) {
  if (from >= end_second() || (to <= first_second() && from < first_second())) return;
  if (result_.entries == std::min(room_.size(), most_entries)) {
    ++result_.left_out;
    return;
  }
  const bool of_a_rule = event_.repeats.freq != rule::every::none;
  of_rule_[result_.entries]   = {.uid = of_a_rule ? event_.uid : 0, .from = from};
  room_[result_.entries++] = {.from       = from,
                              .to         = to,
                              .whole_days = event_.from.is == moment::kind::date,
                              .title      = event_.title,
                              .place      = event_.place};
}

void reader::drop_the_replaced() {
  const auto is_replaced = [&](const occurrence& o) {
    return o.uid != 0 && std::ranges::any_of(std::span{replaced_}.first(replaced_count_), [&](const occurrence& r) {
             return r.uid == o.uid && r.from == o.from;
           });
  };
  std::size_t kept = 0;
  for (std::size_t i = 0; i < result_.entries; ++i)
    if (!is_replaced(of_rule_[i])) room_[kept++] = room_[i];
  result_.entries = kept;
}

result reader::finish() {
  if (line_bytes_ > 0) end_of_line();
  line_ended_ = false;
  drop_the_replaced();
  std::ranges::sort(room_.first(result_.entries), [](const entry& a, const entry& b) {
    return a.from != b.from ? a.from < b.from : a.whole_days && !b.whole_days;
  });
  return result_;
}

}  // namespace ical
