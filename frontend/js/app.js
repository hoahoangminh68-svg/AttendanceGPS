
// Bảo vệ trang giáo viên
function checkTeacherAccess() {
    const token = localStorage.getItem("authToken");
    const role = localStorage.getItem("userRole");

    if (!token || role !== "teacher") {
        window.location.href = "../index.html";
        return false;
    }

    return true;
}

// Đăng xuất
async function handleLogout() {
    try {
        await logoutAPI();
    } catch (error) {
        console.error("Lỗi đăng xuất:", error.message);
    } finally {
        localStorage.removeItem("authToken");
        localStorage.removeItem("userRole");
        localStorage.removeItem("userId");

        window.location.href = "../index.html";
    }
}

// Đếm số phần tử từ dữ liệu API
function countItems(data, key) {
    const items = data[key];

    if (Array.isArray(items)) {
        return items.length;
    }

    if (items && typeof items === "object") {
        return Object.keys(items).length;
    }

    return 0;
}

// Tải dữ liệu tổng quan
async function loadDashboard() {
    try {
        const [classesData, roomsData, sessionsData] = await Promise.all([
            apiRequest("/api/classes"),
            apiRequest("/api/rooms"),
            apiRequest("/api/sessions")
        ]);

        document.getElementById("totalClasses").textContent =
            countItems(classesData, "classes");

        document.getElementById("totalRooms").textContent =
            countItems(roomsData, "rooms");

        const sessions = sessionsData.sessions;

        let activeCount = 0;

        if (Array.isArray(sessions)) {
            activeCount = sessions.filter(
                session => session.status === "open"
            ).length;
        } else if (sessions && typeof sessions === "object") {
            activeCount = Object.values(sessions).filter(
                session => session.status === "open"
            ).length;
        }

        document.getElementById("activeSessions").textContent =
            activeCount;

    } catch (error) {
        console.error("Không thể tải dashboard:", error.message);

        document.getElementById("totalClasses").textContent = "!";
        document.getElementById("totalRooms").textContent = "!";
        document.getElementById("activeSessions").textContent = "!";
    }
}

// Khởi tạo dashboard
document.addEventListener("DOMContentLoaded", () => {
    if (!checkTeacherAccess()) return;

    document.getElementById("logoutButton")
        .addEventListener("click", handleLogout);

    loadDashboard();
});
