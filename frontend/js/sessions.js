function addCell(row, value) {
    const cell = document.createElement("td");
    cell.textContent = value ?? "";
    row.appendChild(cell);
}
// Kiểm tra quyền giáo viên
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
        console.error(error.message);
    } finally {
        localStorage.removeItem("authToken");
        localStorage.removeItem("userRole");
        localStorage.removeItem("userId");
        window.location.href = "../index.html";
    }
}

// Tạo ô lựa chọn
function addOption(select, value, label) {
    const option = document.createElement("option");
    option.value = value;
    option.textContent = label;
    select.appendChild(option);
}

// Tải danh sách lớp học
async function loadClassOptions() {
    const select = document.getElementById("classSelect");

    try {
        const result = await apiRequest("/api/classes");
        const classes = Array.isArray(result.classes)
            ? result.classes
            : Object.values(result.classes || {});

        select.innerHTML = "";
        addOption(select, "", "-- Chọn lớp học --");

        classes.forEach(item => {
            addOption(
                select,
                item.id,
                `${item.class_name} - ${item.subject_name}`
            );
        });

    } catch (error) {
        select.innerHTML = "";
        addOption(select, "", "Không tải được lớp học");
        console.error(error.message);
    }
}

// Tải danh sách phòng học
async function loadRoomOptions() {
    const select = document.getElementById("roomSelect");

    try {
       const result = await apiRequest("/api/rooms");
const rooms = Array.isArray(result)
    ? result
    : Array.isArray(result.rooms)
        ? result.rooms
        : [];
        select.innerHTML = "";
        addOption(select, "", "-- Chọn phòng học --");

        rooms.forEach(room => {
            addOption(select, room.id, room.room_name);
        });

    } catch (error) {
        select.innerHTML = "";
        addOption(select, "", "Không tải được phòng học");
        console.error(error.message);
    }
}

// Tạo buổi học



async function createSession(event) {
    event.preventDefault();

    const classId = Number(document.getElementById("classSelect").value);
    const roomId = Number(document.getElementById("roomSelect").value);
    const mode = document.getElementById("scheduleMode").value;

    const message = document.getElementById("sessionMessage");
    const button = document.getElementById("createSessionButton");

    message.style.color = "#dc2626";
    message.textContent = "";

    if (!Number.isInteger(classId) || classId <= 0 ||
        !Number.isInteger(roomId) || roomId <= 0) {
        message.textContent = "Vui long chon lop hoc va phong hoc.";
        return;
    }

    const payload = {
        class_id: classId,
        room_id: roomId
    };

    if (mode === "scheduled") {
        const scheduledStart = document.getElementById("scheduledStart").value;
        const checkinDeadline = document.getElementById("checkinDeadline").value;
        const scheduledEnd = document.getElementById("scheduledEnd").value;

        if (!scheduledStart || !checkinDeadline || !scheduledEnd) {
            message.textContent = "Vui long nhap day du thoi gian.";
            return;
        }

        const start = new Date(scheduledStart);
        const deadline = new Date(checkinDeadline);
        const end = new Date(scheduledEnd);

        if (!(start < deadline && deadline <= end)) {
            message.textContent = "Thoi gian khong hop le.";
            return;
        }

        payload.scheduled_start = scheduledStart.replace("T", " ") + ":00";
        payload.checkin_deadline = checkinDeadline.replace("T", " ") + ":00";
        payload.scheduled_end = scheduledEnd.replace("T", " ") + ":00";
    }

    try {
        button.disabled = true;
        button.textContent = "Dang tao...";

        const result = await apiRequest("/api/sessions", {
            method: "POST",
            body: JSON.stringify(payload)
        });

        message.style.color = "#16a34a";
        message.textContent = result.message || "Tao buoi hoc thanh cong!";

        document.getElementById("createSessionForm").reset();
        document.getElementById("scheduleFields").hidden = true;

        await loadSessions();

    } catch (error) {
        message.style.color = "#dc2626";
        message.textContent = error.message;

    } finally {
        button.disabled = false;
        button.textContent = "Tao buoi hoc";
    }
}

async function loadSessions() {
    const tableBody = document.getElementById("sessionTableBody");
    const message = document.getElementById("sessionListMessage");

    try {
        const result = await apiRequest("/api/sessions");

        const sessions = Array.isArray(result.sessions)
            ? result.sessions
            : Object.values(result.sessions || {});

        tableBody.innerHTML = "";
        message.textContent = "";

        if (sessions.length === 0) {
            const row = document.createElement("tr");
            addCell(row, "Chưa có buổi học nào.");
            row.firstChild.colSpan = 6;
            tableBody.appendChild(row);
            return;
        }

        sessions.forEach(session => {
            const row = document.createElement("tr");

          addCell(row, session.id);
addCell(row, session.class_name);
addCell(row, session.room_name);

const timeText = session.scheduled_start
    ? `Bắt đầu: ${session.scheduled_start}`
    : `Mở lúc: ${session.start_time}`;

addCell(row, timeText);

const statusText = {
    scheduled: "Đã lên lịch",
    open: "Đang mở",
    closed: "Đã đóng"
};

addCell(row, statusText[session.status] || session.status);

const actionCell = document.createElement("td");
            const detailButton = document.createElement("button");
            detailButton.textContent = "Chi tiết";
            detailButton.style.cssText =
                "width:auto;padding:8px 12px;margin-right:6px;background:#2563eb;";
            detailButton.addEventListener("click", () => {
                loadAttendanceDetails(session.id);
            });

            actionCell.appendChild(detailButton);

            if (session.status === "open") {
                const closeButton = document.createElement("button");
                closeButton.textContent = "Đóng";
                closeButton.style.cssText =
                    "width:auto;padding:8px 12px;background:#dc2626;";

                closeButton.addEventListener("click", () => {
                    closeSession(session.id);
                });

                actionCell.appendChild(closeButton);
            }

            row.appendChild(actionCell);
            tableBody.appendChild(row);
        });

    } catch (error) {
        message.textContent = "Không thể tải buổi học: " + error.message;
        tableBody.innerHTML = "";
    }
}

// Đóng buổi học
async function closeSession(sessionId) {
    if (!confirm("Bạn có chắc chắn muốn đóng buổi học này?")) {
        return;
    }

    try {
        await apiRequest("/api/sessions", {
            method: "PUT",
            body: JSON.stringify({
                session_id: Number(sessionId)
            })
        });

        alert("Đã đóng buổi học thành công!");
        await loadSessions();

    } catch (error) {
        alert("Không thể đóng buổi học: " + error.message);
    }
}

// Tải thống kê điểm danh
async function loadAttendanceStatistics(sessionId) {
    const container = document.getElementById("attendanceStatistics");

    try {
        const result = await apiRequest(
            `/api/attendance/statistics?session_id=${encodeURIComponent(sessionId)}`
        );

        container.innerHTML = "";

        const statistics = [
            ["Tổng số sinh viên", result.total_students],
            ["Có mặt", result.present_count],
            ["Vắng mặt", result.absent_count],
            ["Tỷ lệ điểm danh", `${result.attendance_rate}%`]
        ];

        statistics.forEach(([label, value]) => {
            const item = document.createElement("p");
            item.style.marginBottom = "12px";

            const strong = document.createElement("strong");
            strong.textContent = `${label}: `;

            item.append(strong, document.createTextNode(value ?? "--"));
            container.appendChild(item);
        });

    } catch (error) {
        container.textContent = "Không thể tải thống kê: " + error.message;
    }
}

// Tải danh sách sinh viên điểm danh
async function loadAttendanceList(sessionId) {
    const tableBody = document.getElementById("attendanceTableBody");

    try {
        const result = await apiRequest(
            `/api/attendance/session?session_id=${encodeURIComponent(sessionId)}`
        );

        const students = Array.isArray(result.students)
           ? result.students
            : [];

        tableBody.innerHTML = "";

        if (students.length === 0) {
            const row = document.createElement("tr");
            addCell(row, "Lớp chưa có sinh viên đăng ký.");
            row.firstChild.colSpan = 7;
            tableBody.appendChild(row);
            return;
        }

        students.forEach(student => {
            const row = document.createElement("tr");

            const formatTime = value => {
                if (!value) return "--";
                return value;
            };

            const formatDistance = value => {
                if (value == null) return "--";
                return Number(value).toFixed(2);
            };

            const statusText = {
                present: "Có mặt",
                late: "Đi trễ",
                absent: "Vắng mặt",
                not_checked_in: "Chưa check-in"
            };

            addCell(row, student.student_code || "--");
            addCell(row, student.full_name || "--");
            addCell(row, formatTime(student.checkin_time));
            addCell(row, formatTime(student.checkout_time));
            addCell(row, formatDistance(student.distance));
            addCell(row, formatDistance(student.checkout_distance));
            addCell(
                row,
                statusText[student.status] || student.status || "--"
            );

            tableBody.appendChild(row);
        });

    } catch (error) {
        tableBody.innerHTML = "";

        const row = document.createElement("tr");
        addCell(row, "Không thể tải danh sách: " + error.message);
        row.firstChild.colSpan = 7;
        tableBody.appendChild(row);
    }
}
// Xem chi tiết một buổi học
async function loadAttendanceDetails(sessionId) {
    document.getElementById("attendanceMessage").textContent =
        `Đang xem dữ liệu buổi học #${sessionId}`;

    await Promise.all([
        loadAttendanceStatistics(sessionId),
        loadAttendanceList(sessionId)
    ]);
}

// Khởi tạo trang
document.addEventListener("DOMContentLoaded", async () => {
    if (!checkTeacherAccess()) return;

    document.getElementById("logoutButton").addEventListener("click", handleLogout);
    document.getElementById("createSessionForm").addEventListener("submit", createSession);

    const scheduleMode = document.getElementById("scheduleMode");
    const scheduleFields = document.getElementById("scheduleFields");

    scheduleMode.addEventListener("change", () => {
        scheduleFields.hidden = scheduleMode.value !== "scheduled";
    });

    await Promise.all([
        loadClassOptions(),
        loadRoomOptions(),
        loadSessions()
    ]);
});
