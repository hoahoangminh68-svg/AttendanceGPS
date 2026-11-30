function checkStudentAccess() {
    const token = localStorage.getItem("authToken");
    const role = localStorage.getItem("userRole");

    if (!token || role !== "student") {
        window.location.href = "../index.html";
        return false;
    }

    return true;
}

async function handleStudentLogout() {
    try {
        await logoutAPI();
    } catch (error) {
        console.error("Logout error:", error);
    }

    localStorage.removeItem("authToken");
    localStorage.removeItem("userRole");
    localStorage.removeItem("userId");

    window.location.href = "../index.html";
}

function formatDateTime(value) {
    if (!value) return "Chưa xác định";

    const date = new Date(value.replace(" ", "T"));

    if (Number.isNaN(date.getTime())) {
        return value;
    }

    return date.toLocaleString("vi-VN");
}

function renderStudentSessions(sessions) {
    const tableBody = document.getElementById("sessionTableBody");
    const countElement = document.getElementById("openSessionCount");

    countElement.textContent = sessions.length;

    if (sessions.length === 0) {
        tableBody.innerHTML = `
            <tr>
                <td colspan="7">Hiện không có buổi học nào đang mở.</td>
            </tr>
        `;
        return;
    }

    tableBody.innerHTML = "";

    sessions.forEach((session, index) => {
        const row = document.createElement("tr");

        const values = [
            index + 1,
            session.subject_name || "Chưa có tên môn",
            session.class_name || "Chưa có tên lớp",
            session.room_name || "Chưa có phòng",
            formatDateTime(session.start_time),
            session.status || "open"
        ];

        values.forEach(value => {
            const cell = document.createElement("td");
            cell.textContent = value;
            row.appendChild(cell);
        });

        const actionCell = document.createElement("td");
        const button = document.createElement("button");

        button.textContent = "Điểm danh";
        button.type = "button";

        button.addEventListener("click", () => {
            window.location.href =
                `attendance.html?session_id=${encodeURIComponent(session.id)}`;
        });

        actionCell.appendChild(button);
        row.appendChild(actionCell);

        tableBody.appendChild(row);
    });
}

async function loadStudentSessions() {
    const message = document.getElementById("sessionMessage");
    const tableBody = document.getElementById("sessionTableBody");

    message.textContent = "Đang tải danh sách buổi học...";

    try {
        const result = await apiRequest("/api/student/sessions");

        const sessions = Array.isArray(result.sessions)
            ? result.sessions
            : [];

        renderStudentSessions(sessions);
        message.textContent = "";
    } catch (error) {
        message.textContent = error.message;
        tableBody.innerHTML = `
            <tr>
                <td colspan="7">Không thể tải danh sách buổi học.</td>
            </tr>
        `;
    }
}

document.addEventListener("DOMContentLoaded", () => {
    if (!checkStudentAccess()) return;

    document.getElementById("logoutButton")
        .addEventListener("click", handleStudentLogout);

    document.getElementById("refreshButton")
        .addEventListener("click", loadStudentSessions);

    loadStudentSessions();
});
