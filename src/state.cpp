// Имена предметов и улик, вспомогательные предикаты.
#include "state.h"

const char* itemName(Item it) {
    switch (it) {
    case Item::None: return "—";
    case Item::Phone: return "Смартфон";
    case Item::OldPhone: return "Старый телефон";
    case Item::Knife: return "Нож";
    case Item::Bat: return "Бита";
    case Item::Bottle: return "Бутылка";
    case Item::Rope: return "Верёвка";
    case Item::Bucket: return "Ведро";
    case Item::Mop: return "Швабра";
    case Item::Flowers: return "Цветы";
    case Item::Photo: return "Фото";
    case Item::Diary: return "Дневник Эмиля";
    case Item::OfficerNote: return "Записка офицера";
    case Item::DoctorNote: return "Записка врача";
    case Item::Article: return "Статья";
    case Item::EmilMessage: return "Сообщение Эмиля";
    case Item::CameraShot: return "Острый снимок";
    case Item::Uniform: return "Форма";
    case Item::Clothes: return "Одежда";
    case Item::Food: return "Еда";
    case Item::HouseKeys: return "Ключи от дома";
    case Item::ArchiveKeys: return "Ключ от архива";
    }
    return "—";
}

bool itemIsWeapon(Item it) {
    return it == Item::Knife || it == Item::Bat || it == Item::Bottle || it == Item::Rope;
}

bool itemIsClue(Item it) {
    return it == Item::Photo || it == Item::Diary || it == Item::OfficerNote ||
           it == Item::DoctorNote || it == Item::Article || it == Item::EmilMessage ||
           it == Item::CameraShot;
}

const char* clueName(int c) {
    switch (c) {
    case CLUE_EMIL_MESSAGE: return "1. Сообщение Эмиля (старый телефон)";
    case CLUE_PHOTO: return "2. Фото (сцена с матерью)";
    case CLUE_MEMORIAL: return "3. Мемориал (Lindenstraße)";
    case CLUE_DIARY: return "4. Дневник Эмиля";
    case CLUE_TOMMY: return "5. Слово Томми";
    case CLUE_OFFICER: return "6. Записка офицера";
    case CLUE_MIRROR: return "7. Зеркало (сцена с Кайлом)";
    case CLUE_DOCTOR: return "8. Записка врача";
    case CLUE_ARTICLE: return "9. Статья (архив библиотеки)";
    }
    return "?";
}
