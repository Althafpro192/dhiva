#include <iostream>
#include <vector>
#include <string>
#include <iomanip>
#include <limits>
#include <algorithm>
#include <fstream>
#include <cstdlib>
#include <ctime>
#include <sstream>
#include <climits> 
#include <csignal>
#include <sys/stat.h>

#ifdef _WIN32
    #include <windows.h>
    #define SLEEP(ms) Sleep(ms)
    #define MKDIR(path) mkdir(path)
#else
    #include <unistd.h>
    #include <sys/stat.h>
    #define SLEEP(ms) usleep((ms) * 1000)
    #define MKDIR(path) mkdir(path, 0777)
#endif

using namespace std;

// ==========================================
// CONSTANTS & CONFIGURATION
// ==========================================
const int MAX_SHIFTS_PER_EMPLOYEE = 3;
const string ADMIN_PASSWORD = "admin123";
const string DATA_FOLDER = "data/";
const string EMPLOYEES_FILE = DATA_FOLDER + "employees.csv";
const string SHIFTS_FILE = DATA_FOLDER + "shifts.csv";
const string PRODUCTS_FILE = DATA_FOLDER + "products.csv";
const string SALES_FILE = DATA_FOLDER + "sales.csv";
const string INVENTORY_FILE = DATA_FOLDER + "inventory.csv";
const string FINANCE_FILE = DATA_FOLDER + "finance.csv";
const string RESERVATIONS_FILE = DATA_FOLDER + "reservations.csv";
const string LOG_FILE = "error.log";
const double OVERTIME_BONUS_RATE = 0.10;
const double DEFAULT_PERFORMANCE_RATING = 5.0;
const int DEFAULT_INITIAL_STOCK = 50;

// Signal handling
volatile sig_atomic_t g_saveFlag = 0;
class BakerySystem;
extern BakerySystem* g_systemInstance;

// ==========================================
// STRUCTURE DEFINITIONS
// ==========================================
struct Shift {
    string id;
    string position;
    string day;
    string time;
    int capacity;
    int enrolled;
    double payRate;
};

struct Employee {
    string id;
    string name;
    int age;
    string joinDate;
    string lastExperience;
    vector<string> enrolledShifts;
    double totalEarnings;
    int attendance;
    double performanceRating;
    bool overtimeBonusApplied;
};

struct Product {
    string name;
    string category;
    double price;
    double discount = 0.0;
};

struct Sale {
    string productName;
    int quantity;
    double totalPrice;
    string date;
};

struct InventoryItem {
    string productName;
    int stock;
};

struct FinanceRecord {
    string date;
    double revenue;
};

struct Reservation {
    string customerName;
    string productName;
    int quantity;
    string status;
};

// ==========================================
// UTILITY FUNCTIONS
// ==========================================
string trim(const string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (string::npos == first) return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

string getCurrentDate() {
    time_t now = time(0);
    tm* ltm = localtime(&now);
    ostringstream oss;
    oss << (ltm->tm_mday) << "-" 
        << (ltm->tm_mon + 1) << "-" 
        << (ltm->tm_year + 1900);
    return oss.str();
}

void logError(const string& msg) {
    ofstream log(LOG_FILE, ios::app);
    if (log.is_open()) {
        log << "[" << getCurrentDate() << "] ERROR: " << msg << endl;
        log.close();
    }
}

bool confirmAction(const string& action) {
    char choice;
    cout << "[?] Konfirmasi: " << action << " (y/n): ";
    cin >> choice;
    cin.ignore(numeric_limits<streamsize>::max(), '\n'); 
    return (choice == 'y' || choice == 'Y');
}

bool isValidDate(const string& date) {
    if (date.length() != 10) return false;
    int d, m, y;
    char sep1, sep2;
    stringstream ss(date);
    ss >> d >> sep1 >> m >> sep2 >> y;
    if (sep1 != '-' || sep2 != '-') return false;
    if (y < 1900 || y > 2100) return false;
    if (m < 1 || m > 12) return false;
    int daysInMonth[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (m == 2 && ((y%4==0 && y%100!=0) || y%400==0)) daysInMonth[1] = 29;
    if (d < 1 || d > daysInMonth[m-1]) return false;
    return true;
}

bool getValidString(string& value, const string& prompt) {
    while (true) {
        cout << prompt; 
        if (!getline(cin, value)) return false; 
        value = trim(value);
        if (!value.empty()) return true;
    }
}

bool getValidDate(string& value, const string& prompt) {
    while (true) {
        cout << prompt;
        if (!getline(cin, value)) return false;
        value = trim(value);
        if (value.empty()) continue;
        if (isValidDate(value)) return true;
        cout << "\n[!] Format tanggal harus DD-MM-YYYY dan tanggal valid (contoh: 19-12-2008)\n";
    }
}

bool getValidInt(int& value, const string& prompt, int minVal = INT_MIN, int maxVal = INT_MAX) {
    while (true) {
        cout << prompt;
        string line;
        if (!getline(cin, line)) return false;
        if (line.empty()) continue;
        try {
            size_t pos;
            value = stoi(line, &pos);
            if (pos != line.length()) {
                cout << "\n[!] Input harus berupa angka murni.\n";
                continue;
            }
            if (value >= minVal && value <= maxVal) return true;
            cout << "\n[!] Input harus antara " << minVal << " - " << maxVal << "\n";
        } catch (...) {
            cout << "\n[!] Masukkan angka yang valid!\n";
        }
    }
}

bool getValidDouble(double& value, const string& prompt, double minVal = -1e9, double maxVal = 1e9) {
    while (true) {
        cout << prompt;
        string line;
        if (!getline(cin, line)) return false;
        if (line.empty()) continue;
        try {
            size_t pos;
            value = stod(line, &pos);
            if (pos != line.length()) {
                cout << "\n[!] Input harus berupa angka murni.\n";
                continue;
            }
            if (value >= minVal && value <= maxVal) return true;
            cout << "\n[!] Input harus antara " << minVal << " - " << maxVal << "\n";
        } catch (...) {
            cout << "\n[!] Masukkan angka yang valid!\n";
        }
    }
}

// ==========================================
// MAIN SYSTEM CLASS
// ==========================================
class BakerySystem {
private:
    vector<Shift> shiftList;
    vector<Product> bakeryMenu;
    vector<Employee> employees;
    vector<Sale> salesHistory;
    vector<InventoryItem> inventory;
    vector<FinanceRecord> financeRecords;
    vector<Reservation> reservations;
    
    string currentUserId;   // FIX: simpan ID, bukan pointer

    Employee* findEmployeeById(const string& id) {
        for (auto& e : employees) {
            if (trim(e.id) == trim(id)) return &e;
        }
        return nullptr;
    }

    string generateEmployeeId() {
        int maxNum = 0;
        for (const auto& e : employees) {
            if (e.id.length() > 1 && e.id[0] == 'E') {
                try {
                    int num = stoi(e.id.substr(1));
                    if (num > maxNum) maxNum = num;
                } catch(...) {}
            }
        }
        int nextNum = maxNum + 1;
        stringstream ss;
        ss << "E" << setw(3) << setfill('0') << nextNum;
        return ss.str();
    }

    void printCoolHeader() const {
        cout << "\033[1;36m==========================================================\033[0m" << endl;
        cout << "\033[1;33m         WELCOME TO DHIVA'S BAKERY MANAGEMENT SYSTEM        \033[0m" << endl;
        cout << "\033[1;32m              'Every Slice is Baked with Love'           \033[0m" << endl;
        cout << "\033[1;36m==========================================================\033[0m" << endl;
        cout << "What do you want to check today?" << endl << endl;
    }

    void printDivider() const {
        cout << "------------------------------------------------------------------------------------------------------------\n";
    }

    void printShiftHeader() const {
        cout << left << setw(8) << "ID" 
             << setw(15) << "Position" 
             << setw(12) << "Day" 
             << setw(18) << "Hours" 
             << setw(10) << "Rate" 
             << setw(10) << "Status" << endl;
        printDivider();
    }

    void printEmployeeHeader() const {
        cout << left << setw(8) << "ID" 
             << setw(18) << "Name" 
             << setw(6) << "Age" 
             << setw(15) << "Joined" 
             << setw(25) << "Prev. Experience" 
             << setw(15) << "Earnings"
             << setw(12) << "Attendance"
             << setw(12) << "Rating" << endl;
        printDivider();
    }

    void colorfulMessage(const string& msg, const string& colorCode) const {
        cout << "\033[" << colorCode << "m" << msg << "\033[0m" << endl;
    }

    bool hasConflict(const Employee& e, const Shift& newShift) const {
        for (const string& sid : e.enrolledShifts) {
            for (const auto& s : shiftList) {
                if (trim(s.id) == trim(sid) && s.day == newShift.day && s.time == newShift.time) {
                    return true;
                }
            }
        }
        return false;
    }

    void initInventory() {
        inventory.clear();
        for (const auto& p : bakeryMenu) {
            InventoryItem item;
            item.productName = p.name;
            item.stock = DEFAULT_INITIAL_STOCK;
            inventory.push_back(item);
        }
    }

    InventoryItem* findInventory(const string& name) {
        for (auto& item : inventory) {
            if (item.productName == name) return &item;
        }
        return nullptr;
    }

    void initData() {
        shiftList = {
            {"S01", "Head Baker", "Monday", "04:00-12:00", 2, 1, 350.0},
            {"S02", "Pastry Chef", "Monday", "06:00-14:00", 3, 2, 280.0},
            {"S03", "Cashier A", "Monday", "08:00-16:00", 2, 2, 150.0},
            {"S04", "Cashier B", "Monday", "16:00-00:00", 2, 1, 155.0},
            {"S05", "Decorator", "Tuesday", "07:00-15:00", 2, 1, 200.0},
            {"S06", "Oven Master", "Tuesday", "04:00-12:00", 2, 1, 250.0},
            {"S07", "Inventory", "Wednesday", "09:00-17:00", 3, 1, 180.0},
            {"S08", "Cleaning", "Wednesday", "18:00-02:00", 4, 1, 120.0},
            {"S09", "Security", "Thursday", "20:00-04:00", 2, 1, 175.0},
            {"S10", "Manager", "Friday", "08:00-17:00", 1, 1, 500.0},
            {"S11", "Barista", "Saturday", "07:00-15:00", 3, 0, 160.0},
            {"S12", "Delivery", "Saturday", "10:00-18:00", 5, 0, 140.0},
        };

        bakeryMenu = {
            {"Whole Wheat Bread", "Bread", 4.50}, {"Sourdough Loaf", "Bread", 6.00},
            {"Butter Croissant", "Bread", 3.20}, {"Baguette", "Bread", 3.50},
            {"Ciabatta", "Bread", 4.00}, {"Brioche Bun", "Bread", 2.50},
            {"Rye Bread", "Bread", 5.00}, {"Focaccia Herbs", "Bread", 5.50},
            {"Cinnamon Roll", "Bread", 3.80}, {"Garlic Bread", "Bread", 4.20},
            {"Multigrain Bread", "Bread", 4.80}, {"Pumpernickel", "Bread", 6.50},
            {"Bagel Plain", "Bread", 2.00}, {"Cheese Roll", "Bread", 3.00},
            {"Choco Bun", "Bread", 2.80}, {"Milk Toast", "Bread", 3.50},
            {"Raisin Bread", "Bread", 4.50}, {"Pretzel", "Bread", 3.25},
            {"Cornbread", "Bread", 3.75}, {"Banana Bread", "Bread", 5.00},
            {"Anpan (Red Bean)", "Bread", 3.00}, {"Melonpan", "Bread", 3.20},
            {"Dinner Rolls", "Bread", 0.50}, {"Walnut Bread", "Bread", 5.80},
            {"Flatbread", "Bread", 2.50},
            {"Tiramisu", "Dessert", 7.50}, {"New York Cheesecake", "Dessert", 8.00},
            {"Chocolate Lava Cake", "Dessert", 6.50}, {"Apple Pie", "Dessert", 5.50},
            {"Macaron Box (6pcs)", "Dessert", 12.00}, {"Red Velvet Slice", "Dessert", 6.00},
            {"Fruit Tart", "Dessert", 4.50}, {"Panna Cotta", "Dessert", 5.00},
            {"Eclair Chocolate", "Dessert", 3.50}, {"Creme Brulee", "Dessert", 6.50},
            {"Strawberry Shortcake", "Dessert", 7.00}, {"Brownie Fudge", "Dessert", 4.00},
            {"Lemon Meringue", "Dessert", 5.80}, {"Blueberry Muffin", "Dessert", 3.00},
            {"Cannoli", "Dessert", 4.25}, {"Profiteroles", "Dessert", 5.50},
            {"Banoffee Pie", "Dessert", 6.20}, {"Matcha Crepe Cake", "Dessert", 7.50},
            {"Opera Cake", "Dessert", 8.50}, {"Baklava", "Dessert", 4.00},
            {"Pavlova", "Dessert", 5.50}, {"Churros with Choco", "Dessert", 4.50},
            {"Peach Cobbler", "Dessert", 5.00}, {"Bread Pudding", "Dessert", 4.50},
            {"Affogato Special", "Dessert", 5.50},
            {"Vanilla Milkshake", "Beverages", 4.50}, {"Chocolate Blast Shake", "Beverages", 4.80},
            {"Strawberry Smoothies", "Beverages", 5.00}, {"Oreo Crumble Shake", "Beverages", 5.50},
            {"Classic Cola", "Beverages", 2.50}, {"Lemon Sparkling Soda", "Beverages", 3.00},
            {"Blue Ocean Soda", "Beverages", 3.50}, {"Iced Lychee Tea", "Beverages", 3.20},
            {"Peach Garden Tea", "Beverages", 3.20}, {"Thai Milk Tea", "Beverages", 3.50},
            {"Matcha Latte", "Beverages", 4.00}, {"Earl Grey Hot Tea", "Beverages", 2.80},
            {"Americano", "Beverages", 3.00}, {"Cappuccino", "Beverages", 3.80},
            {"Caramel Macchiato", "Beverages", 4.50}, {"Hazelnut Latte", "Beverages", 4.50},
            {"Virgin Mojito", "Beverages", 4.00}, {"Orange Fresh Juice", "Beverages", 3.50},
            {"Avocado Juice", "Beverages", 4.00}, {"Hot Chocolate", "Beverages", 3.80},
            {"Peppermint Tea", "Beverages", 2.80}, {"Root Beer Float", "Beverages", 4.20},
            {"Es Kopi Susu Dhiva", "Beverages", 3.00}, {"Lemonade", "Beverages", 3.00},
            {"Mineral Water", "Beverages", 1.50}
        };

        employees = {
            {"E001", "Dhiva", 22, "01-01-2023", "Grand Hyatt Bakery", {"S10", "S01"}, 850.0, 45, 9.2, false},
            {"E002", "Alen", 21, "12-02-2023", "Starbucks Coffee", {"S03"}, 870.0, 42, 8.8, false},
            {"E003", "Sultan", 23, "05-03-2023", "Security Corp", {"S09"}, 175.0, 38, 8.5, false},
            {"E004", "Verly", 20, "20-03-2023", "Fresh Graduate", {"S02", "S03"}, 430.0, 40, 8.0, false},
            {"E005", "Fransisca", 24, "10-04-2023", "The Harvest", {"S02"}, 280.0, 43, 9.0, false},
        };
    }

public:
    BakerySystem() {
        // Buat folder data jika belum ada
        MKDIR(DATA_FOLDER.c_str());
        initData();
        initInventory();
        
        if (loadData()) {
            // Sinkronisasi inventory dengan menu
            for (const auto& p : bakeryMenu) {
                if (findInventory(p.name) == nullptr) {
                    InventoryItem newItem;
                    newItem.productName = p.name;
                    newItem.stock = DEFAULT_INITIAL_STOCK;
                    inventory.push_back(newItem);
                }
            }
            colorfulMessage("[OK] Data loaded successfully!", "32");
        } else {
            colorfulMessage("[INFO] No saved data found. Using default data.", "33");
        }
    }
    
    ~BakerySystem() {
        saveData();
    }

    bool saveData() {
        // Simpan employees.csv
        ofstream empFile(EMPLOYEES_FILE);
        if (!empFile.is_open()) {
            logError("Cannot open " + EMPLOYEES_FILE);
            return false;
        }
        empFile << "ID,Name,Age,JoinDate,LastExperience,TotalEarnings,Attendance,PerformanceRating,OvertimeBonusApplied,EnrolledShifts\n";
        for (const auto& e : employees) {
            empFile << e.id << "," << e.name << "," << e.age << "," << e.joinDate << ","
                    << e.lastExperience << "," << e.totalEarnings << "," << e.attendance << ","
                    << e.performanceRating << "," << (e.overtimeBonusApplied ? 1 : 0) << ",";
            for (size_t i = 0; i < e.enrolledShifts.size(); i++) {
                empFile << e.enrolledShifts[i];
                if (i < e.enrolledShifts.size() - 1) empFile << ";";
            }
            empFile << "\n";
        }
        empFile.close();

        // Simpan shifts.csv
        ofstream shiftFile(SHIFTS_FILE);
        shiftFile << "ID,Position,Day,Time,Capacity,Enrolled,PayRate\n";
        for (const auto& s : shiftList) {
            shiftFile << s.id << "," << s.position << "," << s.day << "," << s.time << ","
                      << s.capacity << "," << s.enrolled << "," << s.payRate << "\n";
        }
        shiftFile.close();

        // Simpan products.csv
        ofstream prodFile(PRODUCTS_FILE);
        prodFile << "Name,Category,Price,Discount\n";
        for (const auto& p : bakeryMenu) {
            prodFile << p.name << "," << p.category << "," << p.price << "," << p.discount << "\n";
        }
        prodFile.close();

        // Simpan sales.csv
        ofstream salesFile(SALES_FILE);
        salesFile << "ProductName,Quantity,TotalPrice,Date\n";
        for (const auto& s : salesHistory) {
            salesFile << s.productName << "," << s.quantity << "," << s.totalPrice << "," << s.date << "\n";
        }
        salesFile.close();

        // Simpan inventory.csv
        ofstream invFile(INVENTORY_FILE);
        invFile << "ProductName,Stock\n";
        for (const auto& i : inventory) {
            invFile << i.productName << "," << i.stock << "\n";
        }
        invFile.close();

        // Simpan finance.csv
        ofstream finFile(FINANCE_FILE);
        finFile << "Date,Revenue\n";
        for (const auto& f : financeRecords) {
            finFile << f.date << "," << f.revenue << "\n";
        }
        finFile.close();

        // Simpan reservations.csv
        ofstream resFile(RESERVATIONS_FILE);
        resFile << "CustomerName,ProductName,Quantity,Status\n";
        for (const auto& r : reservations) {
            resFile << r.customerName << "," << r.productName << "," << r.quantity << "," << r.status << "\n";
        }
        resFile.close();

        return true;
    }

    bool loadData() {
        bool anyLoaded = false;
        
        // Muat employees.csv
        ifstream empFile(EMPLOYEES_FILE);
        if (empFile.is_open()) {
            employees.clear();
            string line;
            getline(empFile, line); // skip header
            while (getline(empFile, line)) {
                stringstream ss(line);
                string token;
                vector<string> tokens;
                while (getline(ss, token, ',')) tokens.push_back(token);
                if (tokens.size() >= 10) {
                    Employee e;
                    e.id = tokens[0];
                    e.name = tokens[1];
                    e.age = stoi(tokens[2]);
                    e.joinDate = tokens[3];
                    e.lastExperience = tokens[4];
                    e.totalEarnings = stod(tokens[5]);
                    e.attendance = stoi(tokens[6]);
                    e.performanceRating = stod(tokens[7]);
                    e.overtimeBonusApplied = (stoi(tokens[8]) == 1);
                    string shiftsStr = tokens[9];
                    stringstream ss2(shiftsStr);
                    string shiftId;
                    while (getline(ss2, shiftId, ';')) {
                        if (!shiftId.empty()) e.enrolledShifts.push_back(shiftId);
                    }
                    employees.push_back(e);
                }
            }
            empFile.close();
            anyLoaded = true;
        }

        // Muat shifts.csv
        ifstream shiftFile(SHIFTS_FILE);
        if (shiftFile.is_open()) {
            shiftList.clear();
            string line;
            getline(shiftFile, line);
            while (getline(shiftFile, line)) {
                stringstream ss(line);
                string token;
                vector<string> tokens;
                while (getline(ss, token, ',')) tokens.push_back(token);
                if (tokens.size() >= 7) {
                    Shift s;
                    s.id = tokens[0];
                    s.position = tokens[1];
                    s.day = tokens[2];
                    s.time = tokens[3];
                    s.capacity = stoi(tokens[4]);
                    s.enrolled = stoi(tokens[5]);
                    s.payRate = stod(tokens[6]);
                    shiftList.push_back(s);
                }
            }
            shiftFile.close();
            anyLoaded = true;
        }

        // Muat products.csv
        ifstream prodFile(PRODUCTS_FILE);
        if (prodFile.is_open()) {
            bakeryMenu.clear();
            string line;
            getline(prodFile, line);
            while (getline(prodFile, line)) {
                stringstream ss(line);
                string token;
                vector<string> tokens;
                while (getline(ss, token, ',')) tokens.push_back(token);
                if (tokens.size() >= 4) {
                    Product p;
                    p.name = tokens[0];
                    p.category = tokens[1];
                    p.price = stod(tokens[2]);
                    p.discount = stod(tokens[3]);
                    bakeryMenu.push_back(p);
                }
            }
            prodFile.close();
            anyLoaded = true;
        }

        // Muat inventory.csv
        ifstream invFile(INVENTORY_FILE);
        if (invFile.is_open()) {
            inventory.clear();
            string line;
            getline(invFile, line);
            while (getline(invFile, line)) {
                stringstream ss(line);
                string token;
                vector<string> tokens;
                while (getline(ss, token, ',')) tokens.push_back(token);
                if (tokens.size() >= 2) {
                    InventoryItem i;
                    i.productName = tokens[0];
                    i.stock = stoi(tokens[1]);
                    inventory.push_back(i);
                }
            }
            invFile.close();
            anyLoaded = true;
        }

        // Muat sales.csv
        ifstream salesFile(SALES_FILE);
        if (salesFile.is_open()) {
            salesHistory.clear();
            string line;
            getline(salesFile, line);
            while (getline(salesFile, line)) {
                stringstream ss(line);
                string token;
                vector<string> tokens;
                while (getline(ss, token, ',')) tokens.push_back(token);
                if (tokens.size() >= 4) {
                    Sale s;
                    s.productName = tokens[0];
                    s.quantity = stoi(tokens[1]);
                    s.totalPrice = stod(tokens[2]);
                    s.date = tokens[3];
                    salesHistory.push_back(s);
                }
            }
            salesFile.close();
            anyLoaded = true;
        }

        // Muat finance.csv
        ifstream finFile(FINANCE_FILE);
        if (finFile.is_open()) {
            financeRecords.clear();
            string line;
            getline(finFile, line);
            while (getline(finFile, line)) {
                stringstream ss(line);
                string token;
                vector<string> tokens;
                while (getline(ss, token, ',')) tokens.push_back(token);
                if (tokens.size() >= 2) {
                    FinanceRecord f;
                    f.date = tokens[0];
                    f.revenue = stod(tokens[1]);
                    financeRecords.push_back(f);
                }
            }
            finFile.close();
            anyLoaded = true;
        }

        // Muat reservations.csv
        ifstream resFile(RESERVATIONS_FILE);
        if (resFile.is_open()) {
            reservations.clear();
            string line;
            getline(resFile, line);
            while (getline(resFile, line)) {
                stringstream ss(line);
                string token;
                vector<string> tokens;
                while (getline(ss, token, ',')) tokens.push_back(token);
                if (tokens.size() >= 4) {
                    Reservation r;
                    r.customerName = tokens[0];
                    r.productName = tokens[1];
                    r.quantity = stoi(tokens[2]);
                    r.status = tokens[3];
                    reservations.push_back(r);
                }
            }
            resFile.close();
            anyLoaded = true;
        }

        return anyLoaded;
    }

    // ========== MANAJEMEN KARYAWAN ==========
    void hireEmployee() {
        Employee e;
        e.id = generateEmployeeId();
        cout << "Generated Employee ID: " << e.id << endl;
        
        if (!getValidString(e.name, "Name: ")) return;
        if (!getValidInt(e.age, "Age: ", 18, 40)) return;
        if (!getValidDate(e.joinDate, "Join Date (DD-MM-YYYY): ")) return;
        if (!getValidString(e.lastExperience, "Last Experience (e.g., Previous Bakery): ")) return;
        
        e.totalEarnings = 0; e.attendance = 0;
        e.performanceRating = DEFAULT_PERFORMANCE_RATING;
        e.overtimeBonusApplied = false;
        employees.push_back(e);
        saveData();
        colorfulMessage("\n[V] Employee hired successfully! ID: " + e.id, "32");
    }

    void removeEmployee() {
        string id;
        if (!getValidString(id, "Enter Employee ID to remove: ")) return;
        
        if (id == currentUserId) {
            colorfulMessage("[X] Cannot remove yourself while logged in. Please switch account first.", "31");
            return;
        }
        
        auto it = remove_if(employees.begin(), employees.end(), 
            [&](const Employee& e){ return e.id == id; });
        
        if (it != employees.end()) {
            if (confirmAction("Remove employee " + id + " permanently?")) {
                employees.erase(it, employees.end());
                saveData();
                colorfulMessage("[V] Employee removed successfully!", "32");
            }
        } else {
            colorfulMessage("[X] Employee not found.", "31");
        }
    }

    void updateEmployee() {
        string id;
        if (!getValidString(id, "Enter Employee ID to update: ")) return;
        
        for (auto& e : employees) {
            if (e.id == id) {
                cout << "Updating " << e.name << "...\n";
                if (!getValidInt(e.age, "New Age: ", 18, 100)) return;
                if (!getValidString(e.lastExperience, "New Last Experience: ")) return;
                if (!getValidDouble(e.performanceRating, "New Rating (0-10): ", 0, 10)) return;
                saveData();
                colorfulMessage("[V] Employee updated!", "32");
                return;
            }
        }
        colorfulMessage("[X] Employee not found.", "31");
    }

    void markAttendance() {
        string id;
        if (!getValidString(id, "Enter Employee ID: ")) return;
        
        for (auto& e : employees) {
            if (e.id == id) {
                e.attendance++;
                saveData();
                cout << "[V] Attendance marked for " << e.name 
                     << ". Total days: " << e.attendance << endl;
                return;
            }
        }
        colorfulMessage("[X] Employee not found.", "31");
    }

    // ========== MANAJEMEN SHIFT ==========
    void addShift() {
        if (!adminLogin()) return;
        Shift s;
        if (!getValidString(s.id, "Shift ID (e.g., S13): ")) return;
        for (const auto& existing : shiftList) {
            if (existing.id == s.id) {
                colorfulMessage("[X] Shift ID already exists!", "31");
                return;
            }
        }
        if (!getValidString(s.position, "Position: ")) return;
        if (!getValidString(s.day, "Day (e.g., Monday): ")) return;
        if (!getValidString(s.time, "Time (e.g., 09:00-17:00): ")) return;
        if (!getValidInt(s.capacity, "Capacity: ", 1, 20)) return;
        s.enrolled = 0;
        if (!getValidDouble(s.payRate, "Pay Rate: ", 0, 1000)) return;
        shiftList.push_back(s);
        saveData();
        colorfulMessage("[V] Shift added successfully!", "32");
    }

    void removeShift() {
        if (!adminLogin()) return;
        string id;
        if (!getValidString(id, "Shift ID to remove: ")) return;
        auto it = remove_if(shiftList.begin(), shiftList.end(),
            [&](const Shift& s) { return s.id == id; });
        if (it != shiftList.end()) {
            if (confirmAction("Remove shift " + id + "?")) {
                shiftList.erase(it, shiftList.end());
                saveData();
                colorfulMessage("[V] Shift removed.", "32");
            }
        } else {
            colorfulMessage("[X] Shift not found.", "31");
        }
    }

    // ========== MANAJEMEN PRODUK ==========
    void addProduct() {
        if (!adminLogin()) return;
        Product p;
        if (!getValidString(p.name, "Product name: ")) return;
        for (const auto& existing : bakeryMenu) {
            if (existing.name == p.name) {
                colorfulMessage("[X] Product already exists!", "31");
                return;
            }
        }
        if (!getValidString(p.category, "Category (Bread/Dessert/Beverages): ")) return;
        if (!getValidDouble(p.price, "Price: ", 0, 1000)) return;
        p.discount = 0;
        bakeryMenu.push_back(p);
        // Tambahkan ke inventory
        InventoryItem newItem;
        newItem.productName = p.name;
        newItem.stock = DEFAULT_INITIAL_STOCK;
        inventory.push_back(newItem);
        saveData();
        colorfulMessage("[V] Product added successfully!", "32");
    }

    void removeProduct() {
        if (!adminLogin()) return;
        string name;
        if (!getValidString(name, "Product name to remove: ")) return;
        auto it = remove_if(bakeryMenu.begin(), bakeryMenu.end(),
            [&](const Product& p) { return p.name == name; });
        if (it != bakeryMenu.end()) {
            if (confirmAction("Remove product " + name + "?")) {
                bakeryMenu.erase(it, bakeryMenu.end());
                // Hapus dari inventory juga
                inventory.erase(remove_if(inventory.begin(), inventory.end(),
                    [&](const InventoryItem& i) { return i.productName == name; }),
                    inventory.end());
                saveData();
                colorfulMessage("[V] Product removed.", "32");
            }
        } else {
            colorfulMessage("[X] Product not found.", "31");
        }
    }

    // ========== SHIFT ENROLLMENT ==========
    void enrollShift(Employee* user) {
        if (!user) return;
        if (user->enrolledShifts.size() >= MAX_SHIFTS_PER_EMPLOYEE) {
            colorfulMessage("[!] Error: Max limit " + to_string(MAX_SHIFTS_PER_EMPLOYEE) + " shifts reached.", "31");
            return;
        }
        
        string idIn;
        if (!getValidString(idIn, "Enter Shift ID to enroll: ")) return;
        
        for (auto& s : shiftList) {
            if (trim(s.id) == trim(idIn)) {
                if (hasConflict(*user, s)) {
                    colorfulMessage("[X] Conflict detected! Same day & time.", "31");
                    return;
                }
                if (s.enrolled < s.capacity) {
                    if (confirmAction("Enroll ke shift " + s.position + "?")) {
                        s.enrolled++;
                        user->enrolledShifts.push_back(s.id);
                        user->totalEarnings += s.payRate;
                        saveData();
                        colorfulMessage("[V] Success! Enrolled in " + s.position + ".", "32");
                    }
                } else {
                    colorfulMessage("[X] Shift is full!", "31");
                }
                return;
            }
        }
        colorfulMessage("[X] Shift ID not found.", "31");
    }

    void dropShift(Employee* user) {
        if (!user) return;
        if (user->enrolledShifts.empty()) {
            colorfulMessage("[X] You have no shifts to drop.", "31");
            return;
        }
        
        cout << "\nYour enrolled shifts:\n";
        for (size_t i = 0; i < user->enrolledShifts.size(); i++) {
            cout << "  " << (i+1) << ". " << user->enrolledShifts[i] << "\n";
        }
        
        string idDrop;
        if (!getValidString(idDrop, "\nEnter Shift ID to drop: ")) return;
        
        bool found = false;
        for (auto it = user->enrolledShifts.begin(); it != user->enrolledShifts.end(); ++it) {
            if (trim(*it) == trim(idDrop)) {
                found = true;
                if (confirmAction("Drop shift " + trim(*it) + "?")) {
                    bool shiftFoundGlobal = false;
                    for (auto& s : shiftList) {
                        if (trim(s.id) == trim(*it)) {
                            if (s.enrolled > 0) s.enrolled--;
                            user->totalEarnings -= s.payRate;
                            shiftFoundGlobal = true;
                            break;
                        }
                    }
                    if (shiftFoundGlobal) {
                        user->enrolledShifts.erase(it);
                        if (user->enrolledShifts.size() < 3) {
                            user->overtimeBonusApplied = false;
                        }
                        saveData();
                        colorfulMessage("[V] Shift removed successfully.", "32");
                    } else {
                        colorfulMessage("[X] Error: Shift data corrupted. Drop cancelled.", "31");
                    }
                } else {
                    colorfulMessage("[INFO] Action cancelled.", "33");
                }
                break;
            }
        }
        if (!found) {
            colorfulMessage("[X] Shift ID '" + idDrop + "' not found in your schedule.", "31");
        }
    }

    void calculateOvertime(Employee* user) {
        if (!user) return;
        if (user->enrolledShifts.size() == 3 && !user->overtimeBonusApplied) {
            double bonus = OVERTIME_BONUS_RATE * user->totalEarnings;
            cout << "[!] Overtime detected (3 shifts). Bonus " << (OVERTIME_BONUS_RATE*100) 
                 << "% applied: $" << fixed << setprecision(2) << bonus << "\n";
            user->totalEarnings += bonus;
            user->overtimeBonusApplied = true;
            saveData();
        }
    }

    void displayAvailableShifts() const {
        cout << "\n========= AVAILABLE SHIFTS =========\n";
        if (shiftList.empty()) {
            colorfulMessage("[X] No shifts available.", "31");
            return;
        }
        printShiftHeader();
        for (const auto& s : shiftList) {
            string status = (s.enrolled < s.capacity) ? "Available" : "Full";
            cout << left << setw(8) << s.id 
                 << setw(15) << s.position 
                 << setw(12) << s.day 
                 << setw(18) << s.time 
                 << "$" << setw(9) << s.payRate 
                 << setw(10) << status << endl;
        }
        printDivider();
    }

    void viewMySchedule(const Employee* user) const {
        if (!user) return;
        cout << "\n========= MY SCHEDULE =========\n";
        cout << "Employee: " << user->name << endl;
        cout << "Total Shifts: " << user->enrolledShifts.size() << "/" << MAX_SHIFTS_PER_EMPLOYEE << "\n";
        cout << "Total Earnings: $" << fixed << setprecision(2) << user->totalEarnings << endl;
        printDivider();
        
        if (user->enrolledShifts.empty()) {
            colorfulMessage("[X] No shifts enrolled.", "33");
            return;
        }
        
        printShiftHeader();
        for (const string& shiftId : user->enrolledShifts) {
            for (const auto& s : shiftList) {
                if (trim(s.id) == trim(shiftId)) {
                    cout << left << setw(8) << s.id 
                         << setw(15) << s.position 
                         << setw(12) << s.day 
                         << setw(18) << s.time 
                         << "$" << setw(9) << s.payRate 
                         << setw(10) << "Enrolled" << endl;
                    break;
                }
            }
        }
        printDivider();
    }

    // ========== MENU & PROMOSI ==========
    void viewBakeryMenu() const {
        cout << "\n========= BAKERY MENU =========\n";
        if (bakeryMenu.empty()) {
            colorfulMessage("[X] Menu is empty.", "31");
            return;
        }
        cout << left << setw(25) << "Product Name" 
             << setw(15) << "Category" 
             << setw(10) << "Price" 
             << setw(10) << "Discount" 
             << "Final Price" << endl;
        printDivider();
        for (const auto& p : bakeryMenu) {
            double finalPrice = p.price * (1 - p.discount);
            cout << left << setw(25) << p.name 
                 << setw(15) << p.category 
                 << "$" << setw(9) << p.price 
                 << setw(9) << (p.discount * 100) << "%"
                 << "$" << fixed << setprecision(2) << finalPrice << endl;
        }
        printDivider();
    }

    void searchProduct() const {
        string keyword;
        if (!getValidString(keyword, "Enter product keyword: ")) return;
        
        bool found = false;
        for (const auto& p : bakeryMenu) {
            if (p.name.find(keyword) != string::npos) {
                double finalPrice = p.price * (1 - p.discount);
                cout << p.name << " | " << p.category << " | $" << fixed << setprecision(2) << finalPrice << endl;
                found = true;
            }
        }
        if (!found) colorfulMessage("[X] No product found.", "31");
    }

    void sortMenuByPrice() const {
        vector<Product> sorted = bakeryMenu;
        sort(sorted.begin(), sorted.end(), [](const Product& a, const Product& b){
            double finalA = a.price * (1 - a.discount);
            double finalB = b.price * (1 - b.discount);
            return finalA < finalB;
        });
        cout << "\n--- MENU SORTED BY FINAL PRICE ---\n";
        for (const auto& p : sorted) {
            double finalPrice = p.price * (1 - p.discount);
            cout << p.name << " | $" << fixed << setprecision(2) << finalPrice << endl;
        }
    }

    void applyPromotion(const string& category, double discountRate) {
        int count = 0;
        for (auto& p : bakeryMenu) {
            if (p.category == category) {
                p.discount = discountRate;
                count++;
            }
        }
        saveData();
        colorfulMessage("[V] Promotion applied to " + to_string(count) + " items in category: " + category, "32");
    }

    // ========== PENJUALAN & INVENTORI ==========
    void recordSaleWithInventory(const Product& p, int qty) {
        InventoryItem* item = findInventory(p.name);
        if (!item) {
            colorfulMessage("[X] Product not found in inventory.", "31");
            return;
        }
        if (item->stock < qty) {
            colorfulMessage("[X] Not enough stock for " + p.name + ". Current: " + to_string(item->stock), "31");
            return;
        }
        item->stock -= qty;
        
        Sale s;
        s.productName = p.name;
        s.quantity = qty;
        s.totalPrice = p.price * qty * (1 - p.discount);
        s.date = getCurrentDate();
        salesHistory.push_back(s);
        
        cout << "[V] Sale recorded: " << qty << " x " << p.name 
             << " = $" << fixed << setprecision(2) << s.totalPrice << endl;
        cout << "[V] Stock updated. Remaining: " << item->stock << endl;
        saveData();
    }

    void recordFinance(double amount) {
        FinanceRecord f;
        f.date = getCurrentDate();
        f.revenue = amount;
        financeRecords.push_back(f);
        saveData();
    }

    void viewSalesReport() const {
        cout << "\n========= SALES REPORT =========\n";
        double totalRevenue = 0;
        for (const auto& s : salesHistory) {
            cout << s.date << " | " << s.productName << " | Qty: " << s.quantity 
                 << " | $" << fixed << setprecision(2) << s.totalPrice << endl;
            totalRevenue += s.totalPrice;
        }
        cout << "---------------------------------\n";
        cout << "TOTAL REVENUE: $" << fixed << setprecision(2) << totalRevenue << endl;
    }

    void bestSellerReport() const {
        if (salesHistory.empty()) {
            colorfulMessage("[X] No sales recorded.", "31");
            return;
        }
        string bestProduct;
        int maxQty = 0;
        for (const auto& s : salesHistory) {
            if (s.quantity > maxQty) {
                maxQty = s.quantity;
                bestProduct = s.productName;
            }
        }
        cout << "[V] Best Seller: " << bestProduct << " with " << maxQty << " units sold.\n";
    }

    void addStock() {
        string name; 
        int qty;
        if (!getValidString(name, "Product name to add stock: ")) return;
        if (!getValidInt(qty, "Quantity: ", 1, 10000)) return;
        
        InventoryItem* item = findInventory(name);
        if (item) {
            item->stock += qty;
            cout << "[V] Stock updated. Current stock: " << item->stock << endl;
            saveData();
        } else {
            colorfulMessage("[X] Product not found in inventory.", "31");
        }
    }

    void reduceStock() {
        string name; 
        int qty;
        if (!getValidString(name, "Product name to reduce stock: ")) return;
        if (!getValidInt(qty, "Quantity: ", 1, 10000)) return;
        
        InventoryItem* item = findInventory(name);
        if (item) {
            if (item->stock >= qty) {
                item->stock -= qty;
                cout << "[V] Stock reduced. Current stock: " << item->stock << endl;
                saveData();
            } else {
                colorfulMessage("[X] Not enough stock. Available: " + to_string(item->stock), "31");
            }
        } else {
            colorfulMessage("[X] Product not found.", "31");
        }
    }

    void checkOutOfStock() const {
        cout << "\n--- OUT OF STOCK PRODUCTS ---\n";
        bool any = false;
        for (const auto& item : inventory) {
            if (item.stock == 0) {
                cout << "[!] " << item.productName << " is OUT OF STOCK!\n";
                any = true;
            }
        }
        if (!any) colorfulMessage("[OK] All products have stock.", "32");
    }

    void weeklyInventoryReport() const {
        cout << "\n========= WEEKLY INVENTORY REPORT =========\n";
        for (const auto& item : inventory) {
            string status = (item.stock < 10) ? "[LOW]" : (item.stock == 0) ? "[EMPTY]" : "[OK]";
            cout << left << setw(25) << item.productName << " | Stock: " << setw(4) << item.stock << " | " << status << endl;
        }
    }

    // ========== LAPORAN KEUANGAN ==========
    void dailyReport() const {
        cout << "\n========= DAILY FINANCIAL REPORT =========\n";
        double total = 0;
        string today = getCurrentDate();
        for (const auto& f : financeRecords) {
            if (f.date == today) {
                cout << f.date << " | Revenue: $" << fixed << setprecision(2) << f.revenue << endl;
                total += f.revenue;
            }
        }
        cout << "---------------------------------\n";
        cout << "TOTAL TODAY: $" << fixed << setprecision(2) << total << endl;
    }

    void weeklyReport() const {
        cout << "\n========= WEEKLY FINANCIAL REPORT =========\n";
        double total = 0;
        for (const auto& f : financeRecords) total += f.revenue;
        cout << "TOTAL WEEKLY REVENUE: $" << fixed << setprecision(2) << total << endl;
    }

    void monthlyReport() const {
        cout << "\n========= MONTHLY FINANCIAL REPORT =========\n";
        double total = 0;
        for (const auto& f : financeRecords) total += f.revenue;
        cout << "TOTAL MONTHLY REVENUE: $" << fixed << setprecision(2) << total << endl;
    }

    void exportFinanceReport() const {
        ofstream file("finance_report.txt");
        if (!file.is_open()) {
            logError("Failed to export finance_report.txt");
            return;
        }
        for (const auto& f : financeRecords) {
            file << f.date << " | Revenue: $" << fixed << setprecision(2) << f.revenue << "\n";
        }
        file.close();
        colorfulMessage("[V] Finance report exported to finance_report.txt", "32");
    }

    // ========== RESERVASI ==========
    void makeReservation() {
        Reservation r;
        if (!getValidString(r.customerName, "Customer name: ")) return;
        if (!getValidString(r.productName, "Product name: ")) return;
        if (!getValidInt(r.quantity, "Quantity: ", 1, 1000)) return;
        r.status = "Pending";
        reservations.push_back(r);
        saveData();
        colorfulMessage("[V] Reservation created for " + r.customerName, "32");
    }

    void completeReservation() {
        string name;
        if (!getValidString(name, "Customer name to complete: ")) return;
        
        for (auto& r : reservations) {
            if (r.customerName == name && r.status == "Pending") {
                if (confirmAction("Complete reservation for " + name + "?")) {
                    r.status = "Completed";
                    saveData();
                    colorfulMessage("[V] Reservation completed for " + name, "32");
                }
                return;
            }
        }
        colorfulMessage("[X] Reservation not found or already completed.", "31");
    }

    void viewReservations() const {
        cout << "\n========= RESERVATION LIST =========\n";
        if (reservations.empty()) {
            colorfulMessage("[X] No reservations.", "33");
            return;
        }
        for (const auto& r : reservations) {
            string statusIcon = (r.status == "Completed") ? "[V]" : "[...]";
            cout << statusIcon << " Customer: " << r.customerName << " | Product: " << r.productName 
                 << " | Qty: " << r.quantity << " | Status: " << r.status << endl;
        }
    }

    // ========== EKSPOR DATA LENGKAP ==========
    void exportAllData() const {
        string folder = "backup_" + getCurrentDate();
        MKDIR(folder.c_str());
        
        #ifdef _WIN32
            string copyCmd = "copy " + DATA_FOLDER + "*.csv " + folder;
            system(copyCmd.c_str());
        #else
            string copyCmd = "cp " + DATA_FOLDER + "*.csv " + folder;
            system(copyCmd.c_str());
        #endif
        colorfulMessage("[V] All data exported to folder: " + folder, "32");
    }

    // ========== STATISTIK & ANALISIS ==========
    void analyticsDashboard() const {
        if (employees.empty()) {
            colorfulMessage("[X] No employees to analyze.", "31");
            return;
        }
        double avgEarnings = 0;
        for (const auto& e : employees) avgEarnings += e.totalEarnings;
        avgEarnings /= employees.size();
        cout << "\n========= ANALYTICS DASHBOARD =========\n";
        cout << "Average Earnings: $" << fixed << setprecision(2) << avgEarnings << endl;
        cout << "Total Employees: " << employees.size() << endl;
        cout << "Total Shifts: " << shiftList.size() << endl;
    }

    void asciiBarChart(const string& title, const vector<pair<string,int>>& data) const {
        cout << "\n========= " << title << " =========\n";
        for (const auto& d : data) {
            cout << setw(20) << d.first << " | ";
            int barLen = min(d.second, 50);
            for (int i = 0; i < barLen; i++) cout << "#";
            cout << " (" << d.second << ")\n";
        }
    }

    void productStatistics() const {
        if (bakeryMenu.empty()) {
            colorfulMessage("[X] No products to analyze.", "31");
            return;
        }
        vector<pair<string,int>> stats;
        for (const auto& p : bakeryMenu) {
            int totalSold = 0;
            for (const auto& s : salesHistory) {
                if (s.productName == p.name) totalSold += s.quantity;
            }
            if (totalSold > 0) stats.push_back({p.name, totalSold});
        }
        if (stats.empty()) {
            colorfulMessage("[X] No sales data available.", "33");
            return;
        }
        sort(stats.begin(), stats.end(), [](auto& a, auto& b){ return a.second > b.second; });
        size_t limit = min((size_t)10, stats.size());
        asciiBarChart("TOP SELLING PRODUCTS", vector<pair<string,int>>(stats.begin(), stats.begin()+limit));
    }

    void shiftStatistics() const {
        if (shiftList.empty()) {
            colorfulMessage("[X] No shifts to analyze.", "31");
            return;
        }
        vector<pair<string,int>> stats;
        for (const auto& s : shiftList) {
            if (s.enrolled > 0) stats.push_back({s.position, s.enrolled});
        }
        if (stats.empty()) {
            colorfulMessage("[X] No enrollments yet.", "33");
            return;
        }
        sort(stats.begin(), stats.end(), [](auto& a, auto& b){ return a.second > b.second; });
        asciiBarChart("MOST POPULAR SHIFTS", stats);
    }

    void employeeStatistics() const {
        if (employees.empty()) {
            colorfulMessage("[X] No employees to analyze.", "31");
            return;
        }
        vector<pair<string,int>> stats;
        for (const auto& e : employees) {
            if (e.totalEarnings > 0) stats.push_back({e.name, static_cast<int>(e.totalEarnings)});
        }
        if (stats.empty()) {
            colorfulMessage("[X] No earnings data available.", "33");
            return;
        }
        sort(stats.begin(), stats.end(), [](auto& a, auto& b){ return a.second > b.second; });
        size_t limit = min((size_t)10, stats.size());
        asciiBarChart("TOP EARNING EMPLOYEES", vector<pair<string,int>>(stats.begin(), stats.begin()+limit));
    }

    void aboutSystem() const {
        cout << "\n========= ABOUT SYSTEM =========\n";
        cout << "* Dhiva's Bakery Management System v4.0 (Stable & Fixed)\n";
        cout << "## Features:\n";
        cout << "   = Auto-generate Employee ID (3-digit format)\n";
        cout << "   = Date validation (DD-MM-YYYY with leap year check)\n";
        cout << "   = Export all data to CSV\n";
        cout << "   = Add/Remove Shifts and Products\n";
        cout << "   = Data stored in separate CSV files\n";
        cout << "=================================\n";
    }

    void showHelpMenu() const {
        cout << "\n========= ~~ HELP MENU ~~ =========\n";
        cout << " :: SHIFT & SCHEDULE\n";
        cout << "   1. View All Available Shifts\n";
        cout << "   2. Enroll in a New Shift\n";
        cout << "   3. Drop a Shift\n";
        cout << "   4. View My Schedule & Profile\n";
        cout << "\n :: ACCOUNT & ADMIN\n";
        cout << "   5. Change User / Switch Account\n";
        cout << "   6. View Employee Directory (Admin)\n";
        cout << "\n :: PRODUCTS & SALES\n";
        cout << "   7. View Bakery Product Menu\n";
        cout << "   8. Search Product\n";
        cout << "   9. Sort Menu by Price\n";
        cout << "  10. Apply Promotion (Admin)\n";
        cout << "  11. Record Sale (with Inventory)\n";
        cout << "  12. View Sales Report\n";
        cout << "  13. Best Seller Report\n";
        cout << "\n :: EMPLOYEE MANAGEMENT (Admin)\n";
        cout << "  14. Hire Employee\n";
        cout << "  15. Remove Employee\n";
        cout << "  16. Update Employee\n";
        cout << "  17. Mark Attendance\n";
        cout << "  18. Export Employees\n";
        cout << "  19. Analytics Dashboard\n";
        cout << "\n :: INVENTORY\n";
        cout << "  20. Add Stock\n";
        cout << "  21. Reduce Stock\n";
        cout << "  22. Check Out-of-Stock Products\n";
        cout << "  23. Weekly Inventory Report\n";
        cout << "\n :: FINANCE\n";
        cout << "  24. Daily Financial Report\n";
        cout << "  25. Weekly Financial Report\n";
        cout << "  26. Monthly Financial Report\n";
        cout << "  27. Export Finance Report\n";
        cout << "\n :: RESERVATIONS\n";
        cout << "  28. Make Reservation\n";
        cout << "  29. Complete Reservation\n";
        cout << "  30. View Reservations\n";
        cout << "\n :: ANALYTICS\n";
        cout << "  31. Product Statistics\n";
        cout << "  32. Shift Statistics\n";
        cout << "  33. Employee Statistics\n";
        cout << "\n :: MANAGEMENT (Admin)\n";
        cout << "  36. Add New Shift\n";
        cout << "  37. Remove Shift\n";
        cout << "  38. Add New Product\n";
        cout << "  39. Remove Product\n";
        cout << "\n :: DATA\n";
        cout << "  35. Export All Data (CSV)\n";
        cout << "  34. About System\n";
        cout << "   0. Exit & Save Data\n";
        cout << "=================================\n";
    }

    void run() {
        printCoolHeader();

        string empId;
        cout << "Enter Employee ID to Login (e.g., E001): ";
        cin >> empId;
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        
        Employee* user = findEmployeeById(empId);
        if (!user) { 
            colorfulMessage("[X] Invalid ID! Access Denied.", "31");
            return; 
        }
        currentUserId = user->id;   // simpan ID

        colorfulMessage("Hi! Welcome, " + user->name + "! ^_^", "32");
        SLEEP(500);

        int choice;
        do {
            Employee* currentUser = findEmployeeById(currentUserId);
            if (!currentUser) {
                colorfulMessage("[X] Session Error. User lost. Logging out.", "31");
                break;
            }

            cout << "\n\033[1;36m==============================================\033[0m";
            cout << "\n   * USER: " << currentUser->name << " (Age: " << currentUser->age << ")";
            cout << "\n   * JOINED: " << currentUser->joinDate;
            cout << "\n   * EARNINGS: $" << fixed << setprecision(2) << currentUser->totalEarnings;
            cout << "\n   * SHIFTS: " << currentUser->enrolledShifts.size() << "/" << MAX_SHIFTS_PER_EMPLOYEE;
            if (currentUser->performanceRating >= 9.0) {
                cout << "\n   * RATING: Excellent!";
            } else if (currentUser->performanceRating >= 7.0) {
                cout << "\n   * RATING: Good";
            } else {
                cout << "\n   * RATING: Needs Improvement";
            }
            cout << "\n\033[1;36m==============================================\033[0m";
            
            showHelpMenu();
            cout << "\n~~ Select menu (0-39): ";
            
            if (!(cin >> choice)) { 
                cin.clear(); 
                cin.ignore(numeric_limits<streamsize>::max(), '\n'); 
                colorfulMessage("[X] Invalid input. Please enter a number 0-39.", "31");
                SLEEP(1000);
                continue; 
            }
            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            cout << "\n----------------------------------------------\n";
            
            switch (choice) {
                case 1: displayAvailableShifts(); break;
                case 2: enrollShift(currentUser); calculateOvertime(currentUser); break;
                case 3: dropShift(currentUser); break;
                case 4: viewMySchedule(currentUser); break;
                case 5: { 
                    string nextId; 
                    cout << "Enter New Employee ID: "; 
                    cin >> nextId;
                    cin.ignore(numeric_limits<streamsize>::max(), '\n');
                    if (findEmployeeById(nextId)) {
                        currentUserId = nextId;
                        colorfulMessage("[OK] Switched to " + findEmployeeById(nextId)->name, "32");
                    } else {
                        colorfulMessage("[X] ID not found.", "31");
                    }
                    break; 
                }
                case 6: 
                    if(adminLogin()) { 
                        printEmployeeHeader(); 
                        for(const auto& e : employees) {
                            cout << left << setw(8) << e.id << setw(18) << e.name << setw(6) << e.age
                                 << setw(15) << e.joinDate << setw(25) << e.lastExperience
                                 << "$" << fixed << setprecision(2) << e.totalEarnings
                                 << setw(12) << e.attendance << setw(12) << e.performanceRating << endl;
                        } 
                        printDivider(); 
                    }
                    break;
                case 7: viewBakeryMenu(); break;
                case 8: searchProduct(); break;
                case 9: sortMenuByPrice(); break;
                case 10: { 
                    string cat; double disc; 
                    if (adminLogin()) {
                        if (!getValidString(cat, "Category (Bread/Dessert/Beverages): ")) break;
                        if (!getValidDouble(disc, "Discount (0.0-1.0): ", 0.0, 1.0)) break;
                        applyPromotion(cat, disc);
                    }
                    break; 
                }
                case 11: { 
                    viewBakeryMenu();
                    int idx, qty; 
                    cout << "Product Index (1-" << bakeryMenu.size() << "): ";
                    if (!getValidInt(idx, "")) break;
                    if (!getValidInt(qty, "Quantity: ", 1, 1000)) break;
                    if(idx > 0 && idx <= (int)bakeryMenu.size()) {
                        recordSaleWithInventory(bakeryMenu[idx-1], qty);
                        recordFinance(bakeryMenu[idx-1].price * qty * (1 - bakeryMenu[idx-1].discount));
                    } else {
                        colorfulMessage("[X] Invalid index.", "31");
                    }
                    break; 
                }
                case 12: viewSalesReport(); break;
                case 13: bestSellerReport(); break;
                case 14: if(adminLogin()) hireEmployee(); break;
                case 15: if(adminLogin()) removeEmployee(); break;
                case 16: if(adminLogin()) updateEmployee(); break;
                case 17: markAttendance(); break;
                case 18: if(adminLogin()) exportEmployees(); break;
                case 19: if(adminLogin()) analyticsDashboard(); break;
                case 20: addStock(); break;
                case 21: reduceStock(); break;
                case 22: checkOutOfStock(); break;
                case 23: weeklyInventoryReport(); break;
                case 24: dailyReport(); break;
                case 25: weeklyReport(); break;
                case 26: monthlyReport(); break;
                case 27: exportFinanceReport(); break;
                case 28: makeReservation(); break;
                case 29: completeReservation(); break;
                case 30: viewReservations(); break;
                case 31: productStatistics(); break;
                case 32: shiftStatistics(); break;
                case 33: employeeStatistics(); break;
                case 34: aboutSystem(); break;
                case 35: exportAllData(); break;
                case 36: addShift(); break;
                case 37: removeShift(); break;
                case 38: addProduct(); break;
                case 39: removeProduct(); break;
                case 0: 
                    if (confirmAction("Exit and save data?")) {
                        colorfulMessage("\n[INFO] Saving data...", "33");
                        if (saveData()) {
                            colorfulMessage("[OK] Data saved successfully!", "32");
                        } else {
                            colorfulMessage("[X] Failed to save data!", "31");
                        }
                    } else {
                        colorfulMessage("[INFO] Exit cancelled.", "33");
                        choice = -1; // prevent exit
                    }
                    break;
                default: colorfulMessage("[X] Invalid choice! Enter 0-39.", "31");
            }
            
            if (choice != 0) {
                cout << "\n\033[1;30m[Press Enter to continue...]\033[0m";
                cin.get();
            }
            
            if (g_saveFlag) {
                saveData();
                g_saveFlag = 0;
            }
            
        } while(choice != 0);

        colorfulMessage("\n** Thank you for working at Dhiva's Bakery. Have a great day! **", "32");
    }

    void exportEmployees() const {
        // Sudah ada di folder data, cukup salin?
        // Untuk kemudahan, kita buat file employees.csv di root
        ifstream src(EMPLOYEES_FILE);
        ofstream dst("employees.csv");
        if (src.is_open() && dst.is_open()) {
            dst << src.rdbuf();
            src.close();
            dst.close();
            colorfulMessage("[V] Employees exported to employees.csv", "32");
        } else {
            logError("Failed to export employees.csv");
        }
    }

    bool adminLogin() {
        string pass;
        cout << "Enter Admin Password: ";
        cin >> pass;
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        if (pass == ADMIN_PASSWORD) {
            colorfulMessage("[V] Admin access granted!", "32");
            return true;
        }
        colorfulMessage("[X] Wrong password.", "31");
        logError("Failed admin login attempt");
        return false;
    }
};

// Global instance pointer
BakerySystem* g_systemInstance = nullptr;

void signalHandler(int signum) {
    cout << "\n\n[!] Interrupt signal (" << signum << ") received.\n";
    g_saveFlag = 1;
}

int main() {
    #ifdef _WIN32
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD dwMode = 0;
        if (GetConsoleMode(hOut, &dwMode)) {
            dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            SetConsoleMode(hOut, dwMode);
        }
    #endif
    
    signal(SIGINT, signalHandler);

    BakerySystem system;
    g_systemInstance = &system;
    system.run();
    
    return 0;
}