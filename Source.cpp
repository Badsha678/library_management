#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <ctime>
#include <map>

// GLFW includes
#include <GLFW/glfw3.h>

// STB Truetype
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

using namespace std;

// ------------------- Classes -------------------
class Book {
public:
    string isbn;
    string title;
    string author;
    bool issued = false;

    string serialize() const {
        ostringstream o;
        o << isbn << "," << quoted(title) << "," << quoted(author) << "," << issued;
        return o.str();
    }

    static Book deserialize(const string& line) {
        Book b;
        istringstream in(line);
        string token;
        getline(in, b.isbn, ',');
        getline(in, token, ','); b.title = string(token.begin() + 1, token.end() - 1);
        getline(in, token, ','); b.author = string(token.begin() + 1, token.end() - 1);
        getline(in, token); b.issued = (token == "1" || token == "true");
        return b;
    }
};

class Member {
public:
    string id;
    string name;
    string email;

    string serialize() const {
        ostringstream o;
        o << id << "," << quoted(name) << "," << quoted(email);
        return o.str();
    }

    static Member deserialize(const string& line) {
        Member m;
        istringstream in(line);
        string token;
        getline(in, m.id, ',');
        getline(in, token, ','); m.name = string(token.begin() + 1, token.end() - 1);
        getline(in, token); m.email = string(token.begin() + 1, token.end() - 1);
        return m;
    }
};

class Issue {
public:
    string memberId;
    string bookIsbn;
    string date;

    string serialize() const {
        return memberId + "," + bookIsbn + "," + date;
    }

    static Issue deserialize(const string& line) {
        Issue i;
        istringstream in(line);
        getline(in, i.memberId, ',');
        getline(in, i.bookIsbn, ',');
        getline(in, i.date);
        return i;
    }
};

// ------------------- Globals -------------------
vector<Book> books;
vector<Member> members;
vector<Issue> issues;

const string BOOKS_FILE = "books.csv";
const string MEMBERS_FILE = "members.csv";
const string ISSUES_FILE = "issues.csv";

// GLFW and GUI state
GLFWwindow* window;
const int WINDOW_WIDTH = 1200;
const int WINDOW_HEIGHT = 800;

// Input buffers
char isbnInput[256] = "";
char titleInput[256] = "";
char authorInput[256] = "";
char memberIdInput[256] = "";
char memberNameInput[256] = "";
char memberEmailInput[256] = "";
char searchKeyword[256] = "";
char issueMemberId[256] = "";
char issueBookIsbn[256] = "";
char returnMemberId[256] = "";
char returnBookIsbn[256] = "";
char removeIsbnInput[256] = "";
char removeMemberIdInput[256] = "";

string statusMessage = "Welcome to Library Management System";
int currentScreen = 0; // 0: Main Menu, 1: Add Book, 2: Remove Book, etc.
int activeInputField = -1;

// Font rendering
stbtt_bakedchar cdata[96]; // ASCII 32..126 is 95 glyphs
GLuint fontTexture;
float fontSize = 16.0f;

// ------------------- Font Functions -------------------
bool loadFont() {
    // Try to load font file from common locations
    const char* fontPaths[] = {
        "arial.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/truetype/freefont/FreeMono.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
        nullptr
    };

    FILE* fontFile = nullptr;
    const char* foundPath = nullptr;

    for (int i = 0; fontPaths[i] != nullptr; i++) {
        fopen_s(&fontFile, fontPaths[i], "rb");
        if (fontFile) {
            foundPath = fontPaths[i];
            break;
        }
    }

    if (!fontFile) {
        cerr << "Could not load font file. Please provide a .ttf font file named 'arial.ttf' in the same directory." << endl;
        return false;
    }

    cout << "Loaded font from: " << foundPath << endl;

    fseek(fontFile, 0, SEEK_END);
    long size = ftell(fontFile);
    fseek(fontFile, 0, SEEK_SET);

    unsigned char* fontBuffer = new unsigned char[size];
    fread(fontBuffer, 1, size, fontFile);
    fclose(fontFile);

    // Create texture for font
    int texWidth = 512;
    int texHeight = 512;
    unsigned char* tempBitmap = new unsigned char[texWidth * texHeight];
    memset(tempBitmap, 0, texWidth * texHeight); // Clear bitmap

    int result = stbtt_BakeFontBitmap(fontBuffer, 0, fontSize, tempBitmap, texWidth, texHeight, 32, 96, cdata);

    if (result <= 0) {
        cerr << "Failed to bake font bitmap" << endl;
        delete[] fontBuffer;
        delete[] tempBitmap;
        return false;
    }

    // Create OpenGL texture
    glGenTextures(1, &fontTexture);
    glBindTexture(GL_TEXTURE_2D, fontTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, texWidth, texHeight, 0, GL_ALPHA, GL_UNSIGNED_BYTE, tempBitmap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    delete[] fontBuffer;
    delete[] tempBitmap;
    return true;
}

void drawText(float x, float y, const string& text, float r = 1.0f, float g = 1.0f, float b = 1.0f) {
    if (text.empty()) return;

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, fontTexture);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glColor3f(r, g, b);
    glBegin(GL_QUADS);

    float startX = x;

    for (const char& c : text) {
        if (c < 32 || c > 126) continue;

        stbtt_bakedchar* bakedChar = &cdata[c - 32];

        float x0 = startX + bakedChar->xoff;
        float y0 = y - bakedChar->yoff; // Note: y is inverted in OpenGL
        float x1 = x0 + bakedChar->x1 - bakedChar->x0;
        float y1 = y0 - (bakedChar->y1 - bakedChar->y0); // Inverted

        float s0 = bakedChar->x0 / 512.0f;
        float t0 = bakedChar->y0 / 512.0f;
        float s1 = bakedChar->x1 / 512.0f;
        float t1 = bakedChar->y1 / 512.0f;

        glTexCoord2f(s0, t0); glVertex2f(x0, y0);
        glTexCoord2f(s1, t0); glVertex2f(x1, y0);
        glTexCoord2f(s1, t1); glVertex2f(x1, y1);
        glTexCoord2f(s0, t1); glVertex2f(x0, y1);

        startX += bakedChar->xadvance;
    }

    glEnd();
    glDisable(GL_TEXTURE_2D);
}

// ------------------- Persistence -------------------
void loadAll() {
    books.clear();
    members.clear();
    issues.clear();

    ifstream fb(BOOKS_FILE);
    string line;
    while (getline(fb, line)) if (!line.empty()) books.push_back(Book::deserialize(line));

    ifstream fm(MEMBERS_FILE);
    while (getline(fm, line)) if (!line.empty()) members.push_back(Member::deserialize(line));

    ifstream fi(ISSUES_FILE);
    while (getline(fi, line)) if (!line.empty()) issues.push_back(Issue::deserialize(line));
}

void saveAll() {
    ofstream fb(BOOKS_FILE, ios::trunc);
    for (auto& b : books) fb << b.serialize() << "\n";

    ofstream fm(MEMBERS_FILE, ios::trunc);
    for (auto& m : members) fm << m.serialize() << "\n";

    ofstream fi(ISSUES_FILE, ios::trunc);
    for (auto& i : issues) fi << i.serialize() << "\n";
}

// ------------------- Utility -------------------
string currentDate() {
    time_t t = time(nullptr);
    tm now_tm;
    localtime_s(&now_tm, &t);
    char buf[11];
    strftime(buf, sizeof(buf), "%Y-%m-%d", &now_tm);
    return string(buf);
}

void clearInputFields() {
    memset(isbnInput, 0, sizeof(isbnInput));
    memset(titleInput, 0, sizeof(titleInput));
    memset(authorInput, 0, sizeof(authorInput));
    memset(memberIdInput, 0, sizeof(memberIdInput));
    memset(memberNameInput, 0, sizeof(memberNameInput));
    memset(memberEmailInput, 0, sizeof(memberEmailInput));
    memset(searchKeyword, 0, sizeof(searchKeyword));
    memset(issueMemberId, 0, sizeof(issueMemberId));
    memset(issueBookIsbn, 0, sizeof(issueBookIsbn));
    memset(returnMemberId, 0, sizeof(returnMemberId));
    memset(returnBookIsbn, 0, sizeof(returnBookIsbn));
    memset(removeIsbnInput, 0, sizeof(removeIsbnInput));
    memset(removeMemberIdInput, 0, sizeof(removeMemberIdInput));
}

// ------------------- Library Functions -------------------
void addBook() {
    string isbnStr(isbnInput);
    string titleStr(titleInput);
    string authorStr(authorInput);

    if (isbnStr.empty() || titleStr.empty() || authorStr.empty()) {
        statusMessage = "Error: All fields must be filled!";
        return;
    }

    auto it = find_if(books.begin(), books.end(), [&](Book& bk) { return bk.isbn == isbnStr; });
    if (it != books.end()) {
        statusMessage = "Error: A book with this ISBN already exists!";
        return;
    }

    Book b;
    b.isbn = isbnStr;
    b.title = titleStr;
    b.author = authorStr;
    books.push_back(b);
    saveAll();
    clearInputFields();
    statusMessage = "Book added successfully!";
}

void removeBook() {
    string isbnStr(removeIsbnInput);
    if (isbnStr.empty()) {
        statusMessage = "Error: ISBN field is empty!";
        return;
    }

    auto it = remove_if(books.begin(), books.end(), [&](const Book& b) { return b.isbn == isbnStr; });
    if (it != books.end()) {
        books.erase(it, books.end());
        saveAll();
        clearInputFields();
        statusMessage = "Book removed successfully!";
    }
    else {
        statusMessage = "Error: Book not found!";
    }
}

void addMember() {
    string idStr(memberIdInput);
    string nameStr(memberNameInput);
    string emailStr(memberEmailInput);

    if (idStr.empty() || nameStr.empty() || emailStr.empty()) {
        statusMessage = "Error: All fields must be filled!";
        return;
    }

    auto it = find_if(members.begin(), members.end(), [&](Member& mem) { return mem.id == idStr; });
    if (it != members.end()) {
        statusMessage = "Error: A member with this ID already exists!";
        return;
    }

    Member m;
    m.id = idStr;
    m.name = nameStr;
    m.email = emailStr;
    members.push_back(m);
    saveAll();
    clearInputFields();
    statusMessage = "Member added successfully!";
}

void removeMember() {
    string idStr(removeMemberIdInput);
    if (idStr.empty()) {
        statusMessage = "Error: Member ID field is empty!";
        return;
    }

    auto it = remove_if(members.begin(), members.end(), [&](const Member& m) { return m.id == idStr; });
    if (it != members.end()) {
        members.erase(it, members.end());
        saveAll();
        clearInputFields();
        statusMessage = "Member removed successfully!";
    }
    else {
        statusMessage = "Error: Member not found!";
    }
}

void searchBook() {
    string keywordStr(searchKeyword);
    if (keywordStr.empty()) {
        statusMessage = "Please enter a search keyword";
        return;
    }

    vector<Book> results;
    for (auto& b : books) {
        if (b.isbn.find(keywordStr) != string::npos ||
            b.title.find(keywordStr) != string::npos ||
            b.author.find(keywordStr) != string::npos) {
            results.push_back(b);
        }
    }

    if (results.empty()) {
        statusMessage = "No books found matching: " + keywordStr;
    }
    else {
        statusMessage = "Found " + to_string(results.size()) + " book(s) matching: " + keywordStr;
    }
}

void searchMember() {
    string keywordStr(searchKeyword);
    if (keywordStr.empty()) {
        statusMessage = "Please enter a search keyword";
        return;
    }

    vector<Member> results;
    for (auto& m : members) {
        if (m.id.find(keywordStr) != string::npos ||
            m.name.find(keywordStr) != string::npos ||
            m.email.find(keywordStr) != string::npos) {
            results.push_back(m);
        }
    }

    if (results.empty()) {
        statusMessage = "No members found matching: " + keywordStr;
    }
    else {
        statusMessage = "Found " + to_string(results.size()) + " member(s) matching: " + keywordStr;
    }
}

void issueBook() {
    string memberIdStr(issueMemberId);
    string isbnStr(issueBookIsbn);

    if (memberIdStr.empty() || isbnStr.empty()) {
        statusMessage = "Error: Both Member ID and Book ISBN are required!";
        return;
    }

    auto itBook = find_if(books.begin(), books.end(), [&](Book& b) { return b.isbn == isbnStr && !b.issued; });
    auto itMember = find_if(members.begin(), members.end(), [&](Member& m) { return m.id == memberIdStr; });

    if (itBook != books.end() && itMember != members.end()) {
        itBook->issued = true;
        issues.push_back({ memberIdStr, isbnStr, currentDate() });
        saveAll();
        clearInputFields();
        statusMessage = "Book issued successfully!";
    }
    else {
        statusMessage = "Error: Member or Book not found / Book already issued!";
    }
}

void returnBook() {
    string memberIdStr(returnMemberId);
    string isbnStr(returnBookIsbn);

    if (memberIdStr.empty() || isbnStr.empty()) {
        statusMessage = "Error: Both Member ID and Book ISBN are required!";
        return;
    }

    auto itIssue = find_if(issues.begin(), issues.end(), [&](Issue& i) { return i.memberId == memberIdStr && i.bookIsbn == isbnStr; });
    auto itBook = find_if(books.begin(), books.end(), [&](Book& b) { return b.isbn == isbnStr; });

    if (itIssue != issues.end() && itBook != books.end()) {
        itBook->issued = false;
        issues.erase(itIssue);
        saveAll();
        clearInputFields();
        statusMessage = "Book returned successfully!";
    }
    else {
        statusMessage = "Error: Issue record not found!";
    }
}

// ------------------- GUI Rendering -------------------
void drawButton(float x, float y, float width, float height, const string& text) {
    // Draw button background
    glColor3f(0.3f, 0.3f, 0.3f);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + width, y);
    glVertex2f(x + width, y + height);
    glVertex2f(x, y + height);
    glEnd();

    // Draw button border
    glColor3f(0.8f, 0.8f, 0.8f);
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + width, y);
    glVertex2f(x + width, y + height);
    glVertex2f(x, y + height);
    glEnd();

    // Draw button text - centered
    float textWidth = text.length() * 8.0f;
    float textX = x + (width - textWidth) / 2.0f;
    float textY = y + height / 2.0f + 4.0f;
    drawText(textX, textY, text);
}

void drawInputField(float x, float y, float width, float height, const char* text, const string& label, int fieldId) {
    // Draw label
    drawText(x, y - 20, label);

    // Draw input field background
    if (activeInputField == fieldId) {
        glColor3f(0.2f, 0.2f, 0.4f); // Active field - blue tint
    }
    else {
        glColor3f(0.8f, 0.8f, 0.8f); // Inactive field - light gray
    }
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + width, y);
    glVertex2f(x + width, y + height);
    glVertex2f(x, y + height);
    glEnd();

    // Draw input field border
    glColor3f(0.5f, 0.5f, 0.5f);
    glLineWidth(1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + width, y);
    glVertex2f(x + width, y + height);
    glVertex2f(x, y + height);
    glEnd();

    // Draw input text
    drawText(x + 5, y + height / 2 + 4, text, 0.0f, 0.0f, 0.0f);
}

bool isPointInRect(float px, float py, float x, float y, float width, float height) {
    return px >= x && px <= x + width && py >= y && py <= y + height;
}

void renderMainMenu() {
    drawText(50, 750, "Library Management System", 0.0f, 1.0f, 1.0f);
    drawText(50, 720, statusMessage, 1.0f, 1.0f, 0.0f);

    // Main menu buttons
    drawButton(50, 650, 200, 40, "1. Add Book");
    drawButton(50, 600, 200, 40, "2. Remove Book");
    drawButton(50, 550, 200, 40, "3. Add Member");
    drawButton(50, 500, 200, 40, "4. Remove Member");
    drawButton(50, 450, 200, 40, "5. View Records");
    drawButton(50, 400, 200, 40, "6. Search Book");
    drawButton(50, 350, 200, 40, "7. Search Member");
    drawButton(50, 300, 200, 40, "8. Issue Book");
    drawButton(50, 250, 200, 40, "9. Return Book");
    drawButton(50, 200, 200, 40, "10. Exit");
}

void renderAddBook() {
    drawText(50, 750, "Add New Book", 0.0f, 1.0f, 1.0f);
    drawText(50, 720, statusMessage, 1.0f, 1.0f, 0.0f);

    drawInputField(50, 650, 300, 30, isbnInput, "ISBN:", 0);
    drawInputField(50, 580, 300, 30, titleInput, "Title:", 1);
    drawInputField(50, 510, 300, 30, authorInput, "Author:", 2);

    drawButton(50, 450, 120, 40, "Add Book");
    drawButton(180, 450, 120, 40, "Back");
}

void renderRemoveBook() {
    drawText(50, 750, "Remove Book", 0.0f, 1.0f, 1.0f);
    drawText(50, 720, statusMessage, 1.0f, 1.0f, 0.0f);

    drawInputField(50, 650, 300, 30, removeIsbnInput, "Enter ISBN to remove:", 3);

    drawButton(50, 580, 120, 40, "Remove Book");
    drawButton(180, 580, 120, 40, "Back");
}

void renderAddMember() {
    drawText(50, 750, "Add New Member", 0.0f, 1.0f, 1.0f);
    drawText(50, 720, statusMessage, 1.0f, 1.0f, 0.0f);

    drawInputField(50, 650, 300, 30, memberIdInput, "Member ID:", 4);
    drawInputField(50, 580, 300, 30, memberNameInput, "Name:", 5);
    drawInputField(50, 510, 300, 30, memberEmailInput, "Email:", 6);

    drawButton(50, 450, 120, 40, "Add Member");
    drawButton(180, 450, 120, 40, "Back");
}

void renderRemoveMember() {
    drawText(50, 750, "Remove Member", 0.0f, 1.0f, 1.0f);
    drawText(50, 720, statusMessage, 1.0f, 1.0f, 0.0f);

    drawInputField(50, 650, 300, 30, removeMemberIdInput, "Enter Member ID to remove:", 7);

    drawButton(50, 580, 120, 40, "Remove Member");
    drawButton(180, 580, 120, 40, "Back");
}

void renderViewRecords() {
    drawText(50, 750, "View All Records", 0.0f, 1.0f, 1.0f);

    float y = 700;

    // Books section
    drawText(50, y, "Books (" + to_string(books.size()) + "):", 0.0f, 1.0f, 0.0f);
    y -= 30;

    for (int i = 0; i < min(10, (int)books.size()); i++) {
        auto& b = books[i];
        string bookInfo = b.isbn + " - " + b.title;
        if (bookInfo.length() > 40) bookInfo = bookInfo.substr(0, 40) + "...";
        drawText(70, y, bookInfo);
        y -= 20;
    }

    y -= 20;

    // Members section
    drawText(50, y, "Members (" + to_string(members.size()) + "):", 0.0f, 1.0f, 0.0f);
    y -= 30;

    for (int i = 0; i < min(10, (int)members.size()); i++) {
        auto& m = members[i];
        string memberInfo = m.id + " - " + m.name;
        if (memberInfo.length() > 40) memberInfo = memberInfo.substr(0, 40) + "...";
        drawText(70, y, memberInfo);
        y -= 20;
    }

    drawButton(50, 100, 120, 40, "Back");
}

void renderSearchBook() {
    drawText(50, 750, "Search Books", 0.0f, 1.0f, 1.0f);
    drawText(50, 720, statusMessage, 1.0f, 1.0f, 0.0f);

    drawInputField(50, 650, 300, 30, searchKeyword, "Search (ISBN/Title/Author):", 8);

    drawButton(50, 580, 120, 40, "Search");
    drawButton(180, 580, 120, 40, "Back");
}

void renderSearchMember() {
    drawText(50, 750, "Search Members", 0.0f, 1.0f, 1.0f);
    drawText(50, 720, statusMessage, 1.0f, 1.0f, 0.0f);

    drawInputField(50, 650, 300, 30, searchKeyword, "Search (ID/Name/Email):", 9);

    drawButton(50, 580, 120, 40, "Search");
    drawButton(180, 580, 120, 40, "Back");
}

void renderIssueBook() {
    drawText(50, 750, "Issue Book", 0.0f, 1.0f, 1.0f);
    drawText(50, 720, statusMessage, 1.0f, 1.0f, 0.0f);

    drawInputField(50, 650, 300, 30, issueMemberId, "Member ID:", 10);
    drawInputField(50, 580, 300, 30, issueBookIsbn, "Book ISBN:", 11);

    drawButton(50, 510, 120, 40, "Issue Book");
    drawButton(180, 510, 120, 40, "Back");
}

void renderReturnBook() {
    drawText(50, 750, "Return Book", 0.0f, 1.0f, 1.0f);
    drawText(50, 720, statusMessage, 1.0f, 1.0f, 0.0f);

    drawInputField(50, 650, 300, 30, returnMemberId, "Member ID:", 12);
    drawInputField(50, 580, 300, 30, returnBookIsbn, "Book ISBN:", 13);

    drawButton(50, 510, 120, 40, "Return Book");
    drawButton(180, 510, 120, 40, "Back");
}

void render() {
    glClear(GL_COLOR_BUFFER_BIT);
    glLoadIdentity();

    // Set up orthographic projection
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, WINDOW_WIDTH, 0, WINDOW_HEIGHT, -1, 1);
    glMatrixMode(GL_MODELVIEW);

    switch (currentScreen) {
    case 0: renderMainMenu(); break;
    case 1: renderAddBook(); break;
    case 2: renderRemoveBook(); break;
    case 3: renderAddMember(); break;
    case 4: renderRemoveMember(); break;
    case 5: renderViewRecords(); break;
    case 6: renderSearchBook(); break;
    case 7: renderSearchMember(); break;
    case 8: renderIssueBook(); break;
    case 9: renderReturnBook(); break;
    }

    glfwSwapBuffers(window);
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        double x, y;
        glfwGetCursorPos(window, &x, &y);
        float mouseX = (float)x;
        float mouseY = WINDOW_HEIGHT - (float)y; // Flip Y coordinate

        // Handle input field clicks
        activeInputField = -1;

        if (currentScreen == 0) { // Main menu
            if (isPointInRect(mouseX, mouseY, 50, 650, 200, 40)) currentScreen = 1;
            else if (isPointInRect(mouseX, mouseY, 50, 600, 200, 40)) currentScreen = 2;
            else if (isPointInRect(mouseX, mouseY, 50, 550, 200, 40)) currentScreen = 3;
            else if (isPointInRect(mouseX, mouseY, 50, 500, 200, 40)) currentScreen = 4;
            else if (isPointInRect(mouseX, mouseY, 50, 450, 200, 40)) currentScreen = 5;
            else if (isPointInRect(mouseX, mouseY, 50, 400, 200, 40)) currentScreen = 6;
            else if (isPointInRect(mouseX, mouseY, 50, 350, 200, 40)) currentScreen = 7;
            else if (isPointInRect(mouseX, mouseY, 50, 300, 200, 40)) currentScreen = 8;
            else if (isPointInRect(mouseX, mouseY, 50, 250, 200, 40)) currentScreen = 9;
            else if (isPointInRect(mouseX, mouseY, 50, 200, 200, 40)) glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
        else if (currentScreen == 1) { // Add Book
            if (isPointInRect(mouseX, mouseY, 50, 650, 300, 30)) activeInputField = 0;
            else if (isPointInRect(mouseX, mouseY, 50, 580, 300, 30)) activeInputField = 1;
            else if (isPointInRect(mouseX, mouseY, 50, 510, 300, 30)) activeInputField = 2;
            else if (isPointInRect(mouseX, mouseY, 50, 450, 120, 40)) addBook();
            else if (isPointInRect(mouseX, mouseY, 180, 450, 120, 40)) currentScreen = 0;
        }
        else if (currentScreen == 2) { // Remove Book
            if (isPointInRect(mouseX, mouseY, 50, 650, 300, 30)) activeInputField = 3;
            else if (isPointInRect(mouseX, mouseY, 50, 580, 120, 40)) removeBook();
            else if (isPointInRect(mouseX, mouseY, 180, 580, 120, 40)) currentScreen = 0;
        }
        else if (currentScreen == 3) { // Add Member
            if (isPointInRect(mouseX, mouseY, 50, 650, 300, 30)) activeInputField = 4;
            else if (isPointInRect(mouseX, mouseY, 50, 580, 300, 30)) activeInputField = 5;
            else if (isPointInRect(mouseX, mouseY, 50, 510, 300, 30)) activeInputField = 6;
            else if (isPointInRect(mouseX, mouseY, 50, 450, 120, 40)) addMember();
            else if (isPointInRect(mouseX, mouseY, 180, 450, 120, 40)) currentScreen = 0;
        }
        else if (currentScreen == 4) { // Remove Member
            if (isPointInRect(mouseX, mouseY, 50, 650, 300, 30)) activeInputField = 7;
            else if (isPointInRect(mouseX, mouseY, 50, 580, 120, 40)) removeMember();
            else if (isPointInRect(mouseX, mouseY, 180, 580, 120, 40)) currentScreen = 0;
        }
        else if (currentScreen == 5) { // View Records
            if (isPointInRect(mouseX, mouseY, 50, 100, 120, 40)) currentScreen = 0;
        }
        else if (currentScreen == 6) { // Search Book
            if (isPointInRect(mouseX, mouseY, 50, 650, 300, 30)) activeInputField = 8;
            else if (isPointInRect(mouseX, mouseY, 50, 580, 120, 40)) searchBook();
            else if (isPointInRect(mouseX, mouseY, 180, 580, 120, 40)) currentScreen = 0;
        }
        else if (currentScreen == 7) { // Search Member
            if (isPointInRect(mouseX, mouseY, 50, 650, 300, 30)) activeInputField = 9;
            else if (isPointInRect(mouseX, mouseY, 50, 580, 120, 40)) searchMember();
            else if (isPointInRect(mouseX, mouseY, 180, 580, 120, 40)) currentScreen = 0;
        }
        else if (currentScreen == 8) { // Issue Book
            if (isPointInRect(mouseX, mouseY, 50, 650, 300, 30)) activeInputField = 10;
            else if (isPointInRect(mouseX, mouseY, 50, 580, 300, 30)) activeInputField = 11;
            else if (isPointInRect(mouseX, mouseY, 50, 510, 120, 40)) issueBook();
            else if (isPointInRect(mouseX, mouseY, 180, 510, 120, 40)) currentScreen = 0;
        }
        else if (currentScreen == 9) { // Return Book
            if (isPointInRect(mouseX, mouseY, 50, 650, 300, 30)) activeInputField = 12;
            else if (isPointInRect(mouseX, mouseY, 50, 580, 300, 30)) activeInputField = 13;
            else if (isPointInRect(mouseX, mouseY, 50, 510, 120, 40)) returnBook();
            else if (isPointInRect(mouseX, mouseY, 180, 510, 120, 40)) currentScreen = 0;
        }
    }
}

void characterCallback(GLFWwindow* window, unsigned int codepoint) {
    if (activeInputField >= 0) {
        char* targetBuffer = nullptr;

        // Map activeInputField to the correct buffer
        switch (activeInputField) {
        case 0: targetBuffer = isbnInput; break;
        case 1: targetBuffer = titleInput; break;
        case 2: targetBuffer = authorInput; break;
        case 3: targetBuffer = removeIsbnInput; break;
        case 4: targetBuffer = memberIdInput; break;
        case 5: targetBuffer = memberNameInput; break;
        case 6: targetBuffer = memberEmailInput; break;
        case 8: case 9: targetBuffer = searchKeyword; break;
        case 10: targetBuffer = issueMemberId; break;
        case 11: targetBuffer = issueBookIsbn; break;
        case 12: targetBuffer = returnMemberId; break;
        case 13: targetBuffer = returnBookIsbn; break;
        }

        if (targetBuffer) {
            int len = strlen(targetBuffer);
            if (len < 255 && codepoint >= 32 && codepoint <= 126) { // Printable ASCII
                targetBuffer[len] = (char)codepoint;
                targetBuffer[len + 1] = '\0';
            }
        }
    }
}

void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action == GLFW_PRESS || action == GLFW_REPEAT) {
        if (activeInputField >= 0) {
            char* targetBuffer = nullptr;

            // Map activeInputField to the correct buffer
            switch (activeInputField) {
            case 0: targetBuffer = isbnInput; break;
            case 1: targetBuffer = titleInput; break;
            case 2: targetBuffer = authorInput; break;
            case 3: targetBuffer = removeIsbnInput; break;
            case 4: targetBuffer = memberIdInput; break;
            case 5: targetBuffer = memberNameInput; break;
            case 6: targetBuffer = memberEmailInput; break;
            case 8: case 9: targetBuffer = searchKeyword; break;
            case 10: targetBuffer = issueMemberId; break;
            case 11: targetBuffer = issueBookIsbn; break;
            case 12: targetBuffer = returnMemberId; break;
            case 13: targetBuffer = returnBookIsbn; break;
            }

            if (targetBuffer) {
                int len = strlen(targetBuffer);

                if (key == GLFW_KEY_BACKSPACE && len > 0) {
                    targetBuffer[len - 1] = '\0';
                }
                else if (key == GLFW_KEY_ENTER) {
                    // Handle enter key if needed
                }
            }
        }
    }
}

int main() {
    // Initialize GLFW
    if (!glfwInit()) {
        cerr << "Failed to initialize GLFW" << endl;
        return -1;
    }

    // Create window
    window = glfwCreateWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Library Management System", NULL, NULL);
    if (!window) {
        cerr << "Failed to create GLFW window" << endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // Enable vsync

    // Load font
    if (!loadFont()) {
        cerr << "Failed to load font. Text will not be visible." << endl;
        // Continue anyway - the interface will work but without text
    }

    // Set callbacks
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetCharCallback(window, characterCallback);

    // Set up OpenGL
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Load data
    loadAll();

    // Main loop
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        render();
    }

    // Cleanup
    glDeleteTextures(1, &fontTexture);
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}