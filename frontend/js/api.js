
const API_BASE_URL = "";
// Lấy token đăng nhập
function getToken() {
    return localStorage.getItem("authToken");
}

// Gửi request đến backend
async function apiRequest(endpoint, options = {}) {
    const headers = {
        "Content-Type": "application/json",
        ...options.headers
    };

    const token = getToken();

    if (token) {
        headers.Authorization = `Bearer ${token}`;
    }

    const response = await fetch(`${API_BASE_URL}${endpoint}`, {
        ...options,
        headers
    });

    let data;

    try {
        data = await response.json();
    } catch {
        throw new Error("Backend trả về dữ liệu không hợp lệ");
    }

    if (!response.ok) {
        throw new Error(data.error || data.message || "Request thất bại");
    }

    return data;
}

// Đăng nhập
async function loginAPI(email, password) {
    return apiRequest("/api/auth/login", {
        method: "POST",
        body: JSON.stringify({ email, password })
    });
}

// Đăng xuất
async function logoutAPI() {
    return apiRequest("/api/auth/logout", {
        method: "POST"
    });
}
