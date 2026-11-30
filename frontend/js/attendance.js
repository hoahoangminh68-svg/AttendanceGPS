 
function checkStudentAccess() {
    const token = localStorage.getItem("authToken");
    const role = localStorage.getItem("userRole");

    if (!token || role !== "student") {
        window.location.href = "../index.html";
        return false;
    }

    return true;
}

let currentSession = null;
let currentAttendanceRecord = null;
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
    if (!value) return "Chưa thực hiện";

    const date = new Date(String(value).replace(" ", "T"));

    if (Number.isNaN(date.getTime())) return value;

    return date.toLocaleString("vi-VN");
}

function showCheckinMessage(message, type) {
    const element = document.getElementById("checkinMessage");
    element.textContent = message;
    element.className = "message " + type;
}

function showCheckoutMessage(message, type) {
    const element = document.getElementById("checkoutMessage");
    element.textContent = message;
    element.className = "message " + type;
}

async function loadSessionInfo(sessionId) {
    const info = document.getElementById("sessionInfo");

    if (!sessionId) {
        currentSession = null;
        info.textContent =
            "Bạn chưa chọn buổi học. Hãy quay lại trang tổng quan.";
        updateAttendanceButtons(currentAttendanceRecord);
        return;
    }

    try {
        const result = await apiRequest("/api/student/sessions");

        const sessions = Array.isArray(result.sessions)
            ? result.sessions
            : [];

        currentSession = sessions.find(
            item => Number(item.id) === Number(sessionId)
        ) || null;

        if (currentSession) {
            info.textContent =
                `${currentSession.subject_name} - ${currentSession.class_name} | ` +
                `Phòng: ${currentSession.room_name} | Buổi học #${currentSession.id}`;
        } else {
            info.textContent = `Buổi học #${sessionId} không còn mở hoặc không khả dụng.`;
        }

        updateAttendanceButtons(currentAttendanceRecord);

    } catch (error) {
        currentSession = null;
        info.textContent = "Không thể tải thông tin buổi học.";
        updateAttendanceButtons(currentAttendanceRecord);
    }
}

async function loadAttendanceHistory(sessionId) {
    const tbody = document.getElementById("attendanceHistoryBody");
    const message = document.getElementById("historyMessage");

    try {
        const result = await apiRequest("/api/attendance/my");

        const attendance = Array.isArray(result.attendance)
            ? result.attendance
            : [];

        tbody.innerHTML = "";

        if (attendance.length === 0) {
    tbody.innerHTML =
        '<tr><td colspan="8">Bạn chưa có lịch sử điểm danh.</td></tr>';
    message.textContent = "";

    currentAttendanceRecord = null;
    updateAttendanceButtons(null);
    return;
}
        attendance.forEach(item => {
            const row = document.createElement("tr");

            const values = [
                item.subject_name || "",
                item.class_name || "",
                item.room_name || "",
                formatDateTime(item.checkin_time),
                formatDateTime(item.checkout_time),
                item.distance != null
                    ? Number(item.distance).toFixed(2) + " m"
                    : "Không có dữ liệu",
                item.checkout_distance != null
                    ? Number(item.checkout_distance).toFixed(2) + " m"
                    : "Chưa check-out",
                item.status === "present"
                    ? "Có mặt"
                    : item.status === "late"
                        ? "Đi trễ"
                        : item.status
            ];

            values.forEach(value => {
                const cell = document.createElement("td");
                cell.textContent = value;
                row.appendChild(cell);
            });

            tbody.appendChild(row);
        });

        message.textContent =
            `Tổng số lần điểm danh: ${attendance.length}`;

        currentAttendanceRecord = attendance.find(
    item => Number(item.session_id) === Number(sessionId)
) || null;

updateAttendanceButtons(currentAttendanceRecord);

    } catch (error) {
        tbody.innerHTML =
            '<tr><td colspan="8">Không thể tải lịch sử điểm danh.</td></tr>';
        message.textContent = error.message;
    }
}

function updateAttendanceButtons(record) {
    const checkinButton = document.getElementById("checkinButton");
    const checkoutButton = document.getElementById("checkoutButton");

    const sessionStatus = record?.session_status || currentSession?.status;

    if (sessionStatus !== "open") {
        checkinButton.disabled = true;
        checkoutButton.disabled = true;

        if (sessionStatus === "scheduled") {
            checkinButton.textContent = "Buổi học chưa bắt đầu";
            checkoutButton.textContent = "Chưa thể check-out";
        } else {
            checkinButton.textContent = "Buổi học đã đóng";
            checkoutButton.textContent = "Buổi học đã đóng";
        }

        return;
    }

    if (!record) {
        checkinButton.disabled = false;
        checkinButton.textContent = "Lấy vị trí và điểm danh";

        checkoutButton.disabled = true;
        checkoutButton.textContent = "Cần check-in trước";
        return;
    }

    checkinButton.disabled = true;
    checkinButton.textContent = "Đã điểm danh";

    if (record.checkout_time) {
        checkoutButton.disabled = true;
        checkoutButton.textContent = "Đã check-out";
    } else {
        checkoutButton.disabled = false;
        checkoutButton.textContent = "Lấy vị trí và check-out";
    }
}
function getCurrentGPS(onSuccess, onError) {
    if (!navigator.geolocation) {
        onError("Trình duyệt không hỗ trợ định vị GPS.");
        return;
    }

    navigator.geolocation.getCurrentPosition(
        position => {
            onSuccess({
                latitude: position.coords.latitude,
                longitude: position.coords.longitude,
                gps_accuracy: position.coords.accuracy
            });
        },
        error => {
            let message = "Không thể lấy vị trí GPS.";

            if (error.code === 1) {
                message = "Bạn chưa cấp quyền truy cập vị trí.";
            } else if (error.code === 2) {
                message = "Không xác định được vị trí. Hãy bật GPS.";
            } else if (error.code === 3) {
                message = "Lấy vị trí quá thời gian. Hãy thử lại.";
            }

            onError(message);
        },
        {
            enableHighAccuracy: true,
            timeout: 20000,
            maximumAge: 0
        }
    );
}

function performGPSCheckin(sessionId) {
    const button = document.getElementById("checkinButton");

    if (!sessionId) {
        showCheckinMessage("Không tìm thấy mã buổi học.", "error");
        return;
    }

    button.disabled = true;
    button.textContent = "Đang lấy vị trí...";
    showCheckinMessage("Đang xác định vị trí...", "success");

    getCurrentGPS(async gps => {
        try {
            const result = await apiRequest("/api/attendance/checkin", {
                method: "POST",
                body: JSON.stringify({
                    session_id: Number(sessionId),
                    ...gps
                })
            });

            showCheckinMessage(
                `${result.message || "Điểm danh thành công!"} ` +
                `Khoảng cách: ${Number(result.distance).toFixed(2)} m.`,
                "success"
            );

            button.textContent = "Đã điểm danh";
            await loadAttendanceHistory(sessionId);

        } catch (error) {
            showCheckinMessage(error.message, "error");
            button.disabled = false;
            button.textContent = "Thử điểm danh lại";
        }
    }, message => {
        showCheckinMessage(message, "error");
        button.disabled = false;
        button.textContent = "Thử điểm danh lại";
    });
}

function performGPSCheckout(sessionId) {
    const button = document.getElementById("checkoutButton");

    if (!sessionId) {
        showCheckoutMessage("Không tìm thấy mã buổi học.", "error");
        return;
    }

    button.disabled = true;
    button.textContent = "Đang lấy vị trí...";
    showCheckoutMessage("Đang xác định vị trí...", "success");

    getCurrentGPS(async gps => {
        try {
            const result = await apiRequest("/api/attendance/checkout", {
                method: "POST",
                body: JSON.stringify({
                    session_id: Number(sessionId),
                    ...gps
                })
            });

            const distance = result.distance != null
                ? Number(result.distance).toFixed(2) + " m"
                : "Không xác định";

            showCheckoutMessage(
                `${result.message || "Check-out thành công!"} ` +
                `Khoảng cách: ${distance}.`,
                "success"
            );

            button.textContent = "Đã check-out";

            await loadAttendanceHistory(sessionId);

        } catch (error) {
            showCheckoutMessage(error.message, "error");
            button.disabled = false;
            button.textContent = "Thử check-out lại";
        }
    }, message => {
        showCheckoutMessage(message, "error");
        button.disabled = false;
        button.textContent = "Thử check-out lại";
    });
}

document.addEventListener("DOMContentLoaded", () => {
    if (!checkStudentAccess()) return;

    const params = new URLSearchParams(window.location.search);
    const sessionId = params.get("session_id");

    document.getElementById("logoutButton")
        .addEventListener("click", handleStudentLogout);

    document.getElementById("checkinButton")
        .addEventListener("click", () => {
            performGPSCheckin(sessionId);
        });

    document.getElementById("checkoutButton")
        .addEventListener("click", () => {
            performGPSCheckout(sessionId);
        });

    loadSessionInfo(sessionId);
    loadAttendanceHistory(sessionId);
});
