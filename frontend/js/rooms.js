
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

// Lấy danh sách phòng học
async function loadRooms() {
    const tableBody = document.getElementById("roomTableBody");
    const message = document.getElementById("roomListMessage");

    try {
       const result = await apiRequest("/api/rooms");

const rooms = Array.isArray(result)
    ? result
    : Array.isArray(result.rooms)
        ? result.rooms
        : [];

        tableBody.innerHTML = "";
        message.textContent = "";

        if (rooms.length === 0) {
            tableBody.innerHTML = `
                <tr>
                    <td colspan="7">Chưa có phòng học nào.</td>
                </tr>
            `;
            return;
        }

        rooms.forEach((room, index) => {
            const row = document.createElement("tr");

            const values = [
                index + 1,
                room.room_name,
                room.latitude,
                room.longitude,
                room.allowed_radius,
                room.id
            ];

            values.forEach(value => {
                const cell = document.createElement("td");
                cell.textContent = value ?? "";
                row.appendChild(cell);
            });

            const actionCell = document.createElement("td");

            const editButton = document.createElement("button");
            editButton.textContent = "Sửa";
            editButton.style.cssText =
                "width:auto;padding:8px 12px;margin-right:6px;background:#2563eb;";
            editButton.addEventListener("click", () => editRoom(room));

            const deleteButton = document.createElement("button");
            deleteButton.textContent = "Xóa";
            deleteButton.style.cssText =
                "width:auto;padding:8px 12px;background:#dc2626;";
            deleteButton.addEventListener("click", () => deleteRoom(room.id));

            actionCell.append(editButton, deleteButton);
            row.appendChild(actionCell);
            tableBody.appendChild(row);
        });

    } catch (error) {
        message.textContent = "Không thể tải danh sách phòng: " + error.message;
        tableBody.innerHTML = `
            <tr>
                <td colspan="7">Không tải được dữ liệu.</td>
            </tr>
        `;
    }
}
// Lấy tọa độ GPS hiện tại để tạo phòng học
function getCurrentRoomLocation() {
    const button = document.getElementById("getRoomLocationButton");
    const message = document.getElementById("roomLocationMessage");

    if (!navigator.geolocation) {
        message.textContent = "Trình duyệt không hỗ trợ GPS.";
        return;
    }

    button.disabled = true;
    button.textContent = "Đang lấy vị trí...";
    message.textContent = "Vui lòng cho phép truy cập vị trí.";

    navigator.geolocation.getCurrentPosition(
        position => {
            document.getElementById("latitude").value =
                position.coords.latitude;

            document.getElementById("longitude").value =
                position.coords.longitude;

            message.textContent =
                `Đã lấy vị trí thành công (độ chính xác ±${position.coords.accuracy.toFixed(1)} m).`;

            button.disabled = false;
            button.textContent = "Lấy vị trí hiện tại (GPS)";
        },
        error => {
            if (error.code === 1) {
                message.textContent = "Bạn chưa cấp quyền truy cập vị trí.";
            } else if (error.code === 2) {
                message.textContent = "Không xác định được vị trí GPS.";
            } else {
                message.textContent = "Lấy vị trí quá thời gian. Hãy thử lại.";
            }

            button.disabled = false;
            button.textContent = "Lấy vị trí hiện tại (GPS)";
        },
        {
            enableHighAccuracy: true,
            timeout: 20000,
            maximumAge: 0
        }
    );
}
// Thêm phòng học
async function createRoom(event) {
    event.preventDefault();

    const roomName = document.getElementById("roomName").value.trim();
    const latitude = Number(document.getElementById("latitude").value);
    const longitude = Number(document.getElementById("longitude").value);
    const allowedRadius = Number(document.getElementById("allowedRadius").value);

    const message = document.getElementById("roomMessage");
    const button = document.getElementById("createRoomButton");

    message.textContent = "";
    message.style.color = "#dc2626";

    if (!roomName) {
        message.textContent = "Vui lòng nhập tên phòng học.";
        return;
    }

    if (!Number.isFinite(latitude) || latitude < -90 || latitude > 90) {
        message.textContent = "Vĩ độ phải nằm trong khoảng -90 đến 90.";
        return;
    }

    if (!Number.isFinite(longitude) || longitude < -180 || longitude > 180) {
        message.textContent = "Kinh độ phải nằm trong khoảng -180 đến 180.";
        return;
    }

    if (!Number.isFinite(allowedRadius) || allowedRadius <= 0) {
        message.textContent = "Bán kính phải lớn hơn 0.";
        return;
    }

    button.disabled = true;
    button.textContent = "Đang thêm...";

    try {
        await apiRequest("/api/rooms", {
            method: "POST",
            body: JSON.stringify({
                room_name: roomName,
                latitude,
                longitude,
                allowed_radius: allowedRadius
            })
        });

        message.style.color = "#16a34a";
        message.textContent = "Thêm phòng học thành công!";

        document.getElementById("createRoomForm").reset();
        document.getElementById("allowedRadius").value = 50;

        await loadRooms();

    } catch (error) {
        message.textContent = error.message;

    } finally {
        button.disabled = false;
        button.textContent = "Thêm phòng học";
    }
}

// Hiển thị thông tin phòng cần sửa
function editRoom(room) {
    document.getElementById("editRoomId").value = room.id;
    document.getElementById("editRoomName").value = room.room_name;
    document.getElementById("editLatitude").value = room.latitude;
    document.getElementById("editLongitude").value = room.longitude;
    document.getElementById("editAllowedRadius").value = room.allowed_radius;

    document.getElementById("editRoomMessage").textContent = "";
    document.getElementById("editRoomSection").style.display = "block";

    document.getElementById("editRoomSection").scrollIntoView({
        behavior: "smooth"
    });
}

// Lưu thay đổi phòng học
async function updateRoom(event) {
    event.preventDefault();

    const roomId = Number(document.getElementById("editRoomId").value);
    const roomName = document.getElementById("editRoomName").value.trim();
    const latitude = Number(document.getElementById("editLatitude").value);
    const longitude = Number(document.getElementById("editLongitude").value);
    const allowedRadius = Number(document.getElementById("editAllowedRadius").value);

    const message = document.getElementById("editRoomMessage");
    const button = document.getElementById("updateRoomButton");

    message.style.color = "#dc2626";
    message.textContent = "";

    if (!roomName || !Number.isInteger(roomId) || roomId <= 0) {
        message.textContent = "Thông tin phòng học không hợp lệ.";
        return;
    }

    if (!Number.isFinite(latitude) || latitude < -90 || latitude > 90) {
        message.textContent = "Vĩ độ không hợp lệ.";
        return;
    }

    if (!Number.isFinite(longitude) || longitude < -180 || longitude > 180) {
        message.textContent = "Kinh độ không hợp lệ.";
        return;
    }

    if (!Number.isFinite(allowedRadius) || allowedRadius <= 0) {
        message.textContent = "Bán kính phải lớn hơn 0.";
        return;
    }

    button.disabled = true;
    button.textContent = "Đang lưu...";

    try {
        await apiRequest("/api/rooms", {
            method: "PUT",
            body: JSON.stringify({
                room_id: roomId,
                room_name: roomName,
                latitude,
                longitude,
                allowed_radius: allowedRadius
            })
        });

        message.style.color = "#16a34a";
        message.textContent = "Cập nhật phòng học thành công!";

        await loadRooms();

        setTimeout(() => {
            document.getElementById("editRoomSection").style.display = "none";
        }, 700);

    } catch (error) {
        message.textContent = error.message;

    } finally {
        button.disabled = false;
        button.textContent = "Lưu thay đổi";
    }
}

// Xóa phòng học
async function deleteRoom(roomId) {
    if (!confirm("Bạn có chắc chắn muốn xóa phòng học này?")) {
        return;
    }

    try {
        await apiRequest("/api/rooms", {
            method: "DELETE",
            body: JSON.stringify({
                room_id: roomId
            })
        });

        alert("Đã xóa phòng học thành công!");
        await loadRooms();

    } catch (error) {
        alert("Không thể xóa phòng học: " + error.message);
    }
}

// Khởi tạo trang
document.addEventListener("DOMContentLoaded", () => {
    if (!checkTeacherAccess()) return;

    document.getElementById("logoutButton")
        .addEventListener("click", handleLogout);

    document.getElementById("createRoomForm")
        .addEventListener("submit", createRoom);
document.getElementById("getRoomLocationButton")
    .addEventListener("click", getCurrentRoomLocation);
    document.getElementById("editRoomForm")
        .addEventListener("submit", updateRoom);

    document.getElementById("cancelEditButton")
        .addEventListener("click", () => {
            document.getElementById("editRoomSection").style.display = "none";
        });

    loadRooms();
});
