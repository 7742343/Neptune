#pragma once
// Original UTF-16 captions, thirteen original language slots.
namespace neptune::messages::labels {
inline constexpr const char16_t* notice[13]={u"信息",u"Info",u"Thông tin",u"정보",u"Информация",u"Informação",u"ข้อมูล",u"Bilgi",u"Información",u"Info",u"Info",u"Maklumat",u"情報"};
inline constexpr const char16_t* fatal[13]={u"错误",u"Error",u"Lỗi",u"오류",u"Ошибка",u"Erro",u"ข้อผิดพลาด",u"Hata",u"Error",u"Fehler",u"Erreur",u"Ralat",u"エラー"};
inline constexpr const char16_t* accept[13]={u"确认",u"Ok",u"Xác nhận",u"확인",u"ОК",u"OK",u"ตกลง",u"Tamam",u"Aceptar",u"OK",u"OK",u"OK",u"OK"};
inline constexpr const char16_t* exit[13]={u"退出",u"Exit",u"Thoát",u"종료",u"Выход",u"Sair",u"ออก",u"Çıkış",u"Salir",u"Beenden",u"Quitter",u"Keluar",u"終了"};
inline constexpr const char16_t* wait[13]={u"确认(%ds)",u"Ok(%ds)",u"Xác nhận(%ds)",u"확인(%ds)",u"ОК(%ds)",u"OK(%ds)",u"ตกลง(%ds)",u"Tamam(%ds)",u"Aceptar(%ds)",u"OK(%ds)",u"OK(%ds)",u"OK(%ds)",u"OK(%ds)"};
inline constexpr const char16_t* retry_wait[13]={u"重试(%ds)",u"Retry(%ds)",u"Thử lại(%ds)",u"재시도(%ds)",u"Повторить(%ds)",u"Repetir(%ds)",u"ลองใหม่(%ds)",u"Tekrar(%ds)",u"Reintentar(%ds)",u"Wiederholen(%ds)",u"Réessayer(%ds)",u"Cuba lagi(%ds)",u"再試行(%ds)"};
inline constexpr const char16_t* cancel[13]={u"取消",u"Cancel",u"Hủy",u"취소",u"Отмена",u"Cancelar",u"ยกเลิก",u"İptal",u"Cancelar",u"Abbrechen",u"Annuler",u"Batal",u"キャンセル"};
inline constexpr const char16_t* retry[13]={u"重试",u"Retry",u"Thử lại",u"재시도",u"Повторить",u"Repetir",u"ลองใหม่",u"Tekrar",u"Reintentar",u"Wiederholen",u"Réessayer",u"Cuba lagi",u"再試行"};
}
