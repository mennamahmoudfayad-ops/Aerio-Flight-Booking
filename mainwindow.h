#pragma once
// ============================================================================
//  mainwindow.h  -  all screens of the Aerio app (Qt Widgets, C++ only)
//  Intro video -> Search -> Routes -> Seats -> Booked
//                 Hotels -> Hotel details -> Hotel confirmed
//                 My Bookings | Admin dashboard
// ============================================================================
#include <QWidget>
#include <functional>
#include <vector>
#include "BookingSystem.h"
#include "FlightNetwork.h"
#include "HotelSystem.h"

class QButtonGroup;
class QFrame;
class QKeyEvent;
class QLabel;
class QResizeEvent;
class QLineEdit;
class QMediaPlayer;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QToolButton;
class QVBoxLayout;
class QVideoWidget;

class MainWindow : public QWidget {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    enum Page { PSearch = 0, PRoutes, PSeats, PBooked, PBookings, PAdmin, PHotels, PHotelDetail, PHotelDone };

    // ---- setup ----
    void setupIntro();
    void showApp();
    void buildApp();
    QVBoxLayout* createPage(bool dark = false);
    QScrollArea* makeScroll(QWidget* content);
    void updateNav();
    void goBack();
    void goForward();
    void refreshPage(int page);
    void updateTopBar();

    // ---- flight pages ----
    void buildSearchPage();
    void buildRoutesPage();
    void buildSeatPage();
    void buildBookedPage();
    void buildBookingsPage();
    void buildAdminPage();
    void refreshSearchCard();
    void updateSeatBar();
    void onFindRoutes();
    void onRouteChosen(int index);
    void onSeatClicked(int seat);
    void onConfirmSeats();
    void onCancelBooking(const QString& pnr);
    void onUndoCancel(const QString& pnr);
    void onAddFlight();

    // ---- hotel pages ----
    void buildHotelsPage();
    void buildHotelDetailPage();
    void buildHotelDonePage();
    void refreshHotelForm();
    void onSearchHotels();
    void onHotelChosen(int hotelIdx);
    void onConfirmHotel();
    void onCancelHotel(const QString& code);
    void openHotelsForBooking(const Booking& b);
    void updateHotelTotal();

    // ---- pickers (dialogs) ----
    int  pickAirport(const QString& title, int current);
    bool pickDate(const QString& title, const Date& minD, const Date& maxD, Date& value);

    // ---- helpers ----
    QString routeText(const RouteOption& r) const;
    QString timeText(const RouteOption& r) const;
    QString viaText(const RouteOption& r) const;
    QString transitText(const RouteOption& r) const;
    QString passengersText(int adults, int children) const;
    QString money(double v) const;
    QString starsText(int stars) const;
    void addItinerary(QVBoxLayout* lay, const RouteOption& r, const Date& date);
    void pageHeader(QVBoxLayout* lay, int step, const QString& title, const QString& subtitle, bool dark = false);
    void styleSeat(QPushButton* b, int state);
    void addShadow(QWidget* w, int blur = 24, int dy = 8);
    void warn(const QString& text);
    void info(const QString& text);
    QFrame* makeCard(QVBoxLayout*& inner, const char* objectName = "card");
    QLabel* makeLabel(const QString& text, const char* objectName = nullptr);
    QLabel* makeCaps(const QString& text, const char* objectName);
    QLabel* makePill(const QString& text, const char* kind);
    QFrame* makeDash(bool dark = false);
    QPushButton* makeButton(const QString& text, const char* objectName);
    QFrame* makeFieldButton(const QString& caption, QLabel*& valueLabel, const QString& value);

    // ---- core (data structures) ----
    FlightNetwork network_;
    BookingSystem system_;
    HotelSystem   hotels_;

    // ---- intro / shell ----
    QWidget* phone_ = nullptr;                    // phone-sized column, centered in the window
    QStackedWidget* root_ = nullptr;
    QMediaPlayer*   player_ = nullptr;
    QVideoWidget*   videoWidget_ = nullptr;
    bool introDone_ = false;
    bool introHold_ = false;
    QStackedWidget* pages_ = nullptr;
    QWidget* navHolder_ = nullptr;
    QFrame*  navPill_ = nullptr;
    QToolButton* navSearch_ = nullptr;
    QToolButton* navHotels_ = nullptr;
    QToolButton* navBookings_ = nullptr;
    QToolButton* navAdmin_ = nullptr;
    QWidget* topBar_ = nullptr;                    // Back / Next bar
    QPushButton* backBtn_ = nullptr;
    QPushButton* nextBtn_ = nullptr;
    std::vector<int> backStack_;                   // pages visited before the current one
    std::vector<int> forwardStack_;                // pages we can go forward to
    int lastPage_ = 0;
    bool navigating_ = false;

    // ---- page layouts ----
    QVBoxLayout* searchLayout_ = nullptr;
    QVBoxLayout* routesLayout_ = nullptr;
    QVBoxLayout* seatLayout_ = nullptr;
    QVBoxLayout* bookedLayout_ = nullptr;
    QVBoxLayout* bookingsLayout_ = nullptr;
    QVBoxLayout* adminLayout_ = nullptr;
    QVBoxLayout* hotelsLayout_ = nullptr;
    QVBoxLayout* hotelDetailLayout_ = nullptr;
    QVBoxLayout* hotelDoneLayout_ = nullptr;
    QVBoxLayout* hotelResults_ = nullptr;

    // ---- search form state ----
    int fromIdx_ = -1;
    int toIdx_ = -1;
    Date searchDate_;
    int adults_ = 1;
    int children_ = 0;
    QLabel* fromCode_ = nullptr;
    QLabel* fromCity_ = nullptr;
    QLabel* toCode_ = nullptr;
    QLabel* toCity_ = nullptr;
    QLabel* dateValue_ = nullptr;
    QLabel* paxValue_ = nullptr;
    QButtonGroup* priorityGroup_ = nullptr;

    // ---- seats ----
    std::vector<QLineEdit*> nameEdits_;
    std::vector<QWidget*> ageBoxes_;               // child age selectors (nullptr for adults)
    std::vector<int> ages_;
    std::vector<QPushButton*> seatButtons_;
    std::vector<int> selectedSeats_;
    std::vector<int> seatState_;                   // 0 taken, 1 free, 2 yours
    QLabel* barSeats_ = nullptr;
    QLabel* barSub_ = nullptr;
    QLabel* barTotal_ = nullptr;
    QPushButton* barButton_ = nullptr;

    // ---- bookings ----
    QLineEdit* pnrSearch_ = nullptr;

    // ---- hotels ----
    int hotelAirport_ = -1;
    Date hotelDate_;
    int hotelNights_ = 2, hotelAdults_ = 2, hotelChildren_ = 0, hotelRooms_ = 1;
    QLabel* hotelDestValue_ = nullptr;
    QLabel* hotelDateValue_ = nullptr;
    QLabel* hotelStayValue_ = nullptr;
    QButtonGroup* hotelSortGroup_ = nullptr;
    QLineEdit* hotelGuestEdit_ = nullptr;
    QLabel* hotelTotalLabel_ = nullptr;
    QPushButton* hotelConfirmBtn_ = nullptr;
    std::vector<int> hotelList_;
    int hotelSelected_ = -1;
    int roomSelected_ = -1;
    HotelBooking* lastHotelBooking_ = nullptr;

    // ---- current flight booking state ----
    std::vector<RouteOption> options_;
    RouteOption chosen_;
    Date travelDate_;
    std::vector<Date> legDates_;
    std::vector<Passenger> pax_;
    Booking* lastBooking_ = nullptr;
};
