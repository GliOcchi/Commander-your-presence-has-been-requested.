#pragma once
#include "AsiLocale.hpp"

namespace commander_loc {
inline constexpr asi_locale::Translation russianStrings[]{
    {L"%ls wants to see you, Commander.", L"%ls хочет увидеться с вами, коммандер."},
    {L"%ls wants to speak with you, Commander.", L"%ls хочет поговорить с вами, коммандер."},
    {L"%ls would like to talk with you, Commander.", L"%ls хотел бы поговорить с вами, коммандер."},
    {L"Adams", L"Адамс"},
    {L"Ashley", L"Эшли"},
    {L"Board the Normandy to check for conversations.", L"Поднимитесь на борт «Нормандии», чтобы проверить, нет ли там возможности для разговоров."},
    {L"Chakwas", L"Чаквас"},
    {L"Change list key (%ls)", L"Клавиша списка (%ls)"},
    {L"Choose the key that lists crew with unheard dialogue aboard the Normandy.", L"Выберите клавишу для вывода списка членов экипажа с не прослушанными диалогами на «Нормандии»."},
    {L"Color character names", L"Выделение имён"},
    {L"Commander, %ls is looking for you.", L"Коммандер, %ls ищет вас."},
    {L"Commander, %ls mentioned wanting to speak with you.", L"Коммандер, %ls упомянул, что хочет поговорить с вами."},
    {L"Commander, %ls wants to talk with you.", L"Коммандер, %ls хочет поговорить с вами."},
    {L"Commander, %ls would like to see you.", L"Коммандер, %ls хочет увидеться с вами."},
    {L"Commander, I think you'll want to talk to %ls.", L"Коммандер, думаю, вам стоит поговорить с %ls."},
    {L"Commander, your presence has been requested.", L"Коммандер, вас просят подойти."},
    {L"Configure alerts for new crew conversations on the Normandy.", L"Настройка уведомлений о новых диалогах с экипажем на «Нормандии»."},
    {L"Conversation list key unchanged.", L"Клавиша списка диалогов не изменена."},
    {L"Conversation list key: {key}", L"Клавиша списка диалогов: {key}"},
    {L"Could not save the conversation list key.", L"Не удалось сохранить клавишу списка диалогов."},
    {L"F%u", L"F%u"},
    {L"Garrus", L"Гаррус"},
    {L"Ian Ferguson", L"Иэн Фергюсон"},
    {L"Joker", L"Джокер"},
    {L"Kaidan", L"Кайден"},
    {L"Key %u", L"Клавиша %u"},
    {L"Kirrahe", L"Киррахе"},
    {L"Liara", L"Лиара"},
    {L"No pending conversations on the Normandy.", L"На «Нормандии» нет доступных диалогов."},
    {L"Normandy conversation status is unavailable.", L"Статус диалогов «Нормандии» недоступен."},
    {L"NumPad%u", L"NumPad%u"},
    {L"Press a key for the conversation list. Esc cancels.", L"Нажмите клавишу для списка диалогов. Esc — отмена."},
    {L"Pressly", L"Прессли"},
    {L"Ready to talk: {names}", L"Готовы поговорить: {names}"},
    {L"Rentola", L"Рентола"},
    {L"Requisitions Officer", L"Интендант Альянса"},
    {L"Show an alert when new crew dialogue is available aboard the Normandy.", L"Показывать уведомление, когда на борту «Нормандии» доступны новые диалоги с экипажем."},
    {L"Show automatic dialogue alerts", L"Автоматические уведомления о диалогах"},
    {L"Tali", L"Тали"},
    {L"Use character colors for the names in Normandy alerts.", L"Используйте цвета персонажей для имён в уведомлениях «Нормандии»."},
    {L"Wrex", L"Рекс"},
};

inline const wchar_t* text(const wchar_t* english) {
    return asi_locale::translate(russianStrings, english);
}
} // namespace commander_loc
