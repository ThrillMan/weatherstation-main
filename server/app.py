from flask import Flask, render_template, request, jsonify, session, redirect, url_for, send_from_directory
from flask_jwt_extended import create_access_token, jwt_required, get_jwt
from extensions import db, bcrypt, jwt, limiter
from models import Measurement, User, MotionAlert
from datetime import datetime, timezone, timedelta
from functools import wraps
from dotenv import load_dotenv
from sqlalchemy import text
import os
import secrets
import subprocess

load_dotenv()

app = Flask(__name__)

# --- CONFIGURATION ---
app.config['SQLALCHEMY_DATABASE_URI'] = 'sqlite:///site.db'
app.config['SQLALCHEMY_TRACK_MODIFICATIONS'] = False
app.config['SECRET_KEY'] = os.getenv("SECRET_KEY", secrets.token_urlsafe(32))
app.config['JWT_SECRET_KEY'] = os.getenv("JWT_SECRET_KEY", secrets.token_urlsafe(32))
app.config['JWT_ACCESS_TOKEN_EXPIRES'] = timedelta(minutes=15)

DEVICE_API_KEY = os.getenv("API_KEY")
IMAGE_FOLDER = os.path.join(app.root_path, 'static', 'images')
os.makedirs(IMAGE_FOLDER, exist_ok=True)

# --- INITIALISATION DES EXTENSIONS ---
db.init_app(app)
bcrypt.init_app(app)
jwt.init_app(app)
limiter.init_app(app)

# --- DÉCORATEURS DE SÉCURITÉ ---
def role_required(*allowed_roles):
    def decorator(fn):
        @wraps(fn)
        @jwt_required()
        def wrapper(*args, **kwargs):
            claims = get_jwt()
            role = claims.get("role")
            if role not in allowed_roles:
                return jsonify({"error": "Forbidden"}), 403
            return fn(*args, **kwargs)
        return wrapper
    return decorator

def require_api_key(f):
    @wraps(f)
    def decorated(*args, **kwargs):
        key = request.headers.get('X-API-Key')
        if not key or key != DEVICE_API_KEY:
            return jsonify({"error": "Unauthorized device"}), 401
        return f(*args, **kwargs)
    return decorated

# --- AUTHENTIFICATION ---
@app.route('/')
def index():
    return redirect(url_for('login'))

@app.route('/login', methods=['GET', 'POST'])
def login():
    if request.method == 'GET':
        return render_template('login.html')
    return handle_login_post()

def handle_login_post():
    data = request.get_json() if request.is_json else request.form
    username = data.get('username', '').strip()
    password = data.get('password', '')

    # vulnerability - raw sql query letting a blind sql injection happen
    query = f"SELECT id FROM users WHERE username = '{username}'"
    
    try:
        result = db.session.execute(text(query)).fetchone()

        user = None
        if result:
            user = User.query.get(result[0])

        if not user:
            return jsonify({"error": "User not found"}), 401 # here we know that the login was not ok
        if not user.check_password(password):
            return jsonify({"error": "Invalid credentials"}), 401 #  here we know that the login  was ok
        # a needed base for blind sql injection so the specific requests differ in length

        access_token = create_access_token(
            identity=str(user.id),
            additional_claims={"role": user.role}
        )
        return jsonify({"access_token": access_token, "role": user.role}), 200

    except Exception:
        return jsonify({"error": "Invalid credentials"}), 401

# --- ROUTES API DONNÉES (POUR LE DASHBOARD) ---
@app.route('/dashboard')
def dashboard():
    return render_template('interface.html')

@app.route('/api/data')
@role_required('admin', 'user', 'guest')
def get_data():
    role = get_jwt().get("role")
    measurements = Measurement.query.order_by(Measurement.timestamp.desc()).limit(20).all()
    measurements.reverse()

    # Le Guest ne voit que la température
    if role == "guest":
        return jsonify([{'timestamp': m.timestamp.strftime('%H:%M:%S'), 'temperature': m.temperature} for m in measurements])

    return jsonify([{
        'timestamp': m.timestamp.isoformat() + 'Z',
        'temperature': m.temperature,
        'humidity': m.humidity,
        'pressure': m.pressure
    } for m in measurements])

# --- ROUTES CAMÉRA ET MOUVEMENT ---
@app.route('/api/motion')
@role_required('admin', 'user', 'guest')
def get_motion_status():
    role = get_jwt().get("role")
    last_alert = MotionAlert.query.order_by(MotionAlert.timestamp.desc()).first()
    motion_active = False
    if last_alert:
        if (datetime.utcnow() - last_alert.timestamp).total_seconds() < 8:
            motion_active = True

    return jsonify({
        "motion": motion_active,
        "capture_url": url_for('static', filename=f'images/{last_alert.image_filename}') if last_alert and role == 'admin' else None,
        "last_event": {"timestamp": last_alert.timestamp.strftime('%H:%M:%S')} if last_alert else None
    })

@app.route('/api/motion/history')
@role_required('admin')
def get_motion_history():
    alerts = MotionAlert.query.order_by(MotionAlert.timestamp.desc()).limit(12).all()
    return jsonify([{
        "image_url": url_for('static', filename=f'images/{a.image_filename}'),
        "timestamp": a.timestamp.isoformat() + 'Z'
    } for a in alerts])

@app.route('/api/camera/stream')
@role_required('admin')
def last_capture_as_stream():
    last_alert = MotionAlert.query.order_by(MotionAlert.timestamp.desc()).first()
    if last_alert:
        return send_from_directory(IMAGE_FOLDER, last_alert.image_filename)
    return "No image yet", 404

# --- RÉCEPTION DE L'ESP32 ---
@app.route('/measurements', methods=['POST'])
@require_api_key
def measurements():
    data = request.get_json()
    if not data: return jsonify({"error": "No data"}), 400

    if data.get('alert') == 'motion_detected':
        ts_str = datetime.now().strftime("%Y%m%d-%H%M%S")
        filename = f"motion_{ts_str}.jpg"
        filepath = os.path.join(IMAGE_FOLDER, filename)
        
        # Capture photo
        subprocess.run(["rpicam-jpeg", "-o", filepath, "--width", "1280", "--height", "720", "--nopreview", "--timeout", "1"])
        
        new_alert = MotionAlert(distance=float(data.get('distance', 0)), image_filename=filename)
        db.session.add(new_alert)
        db.session.commit()
        return jsonify({"status": "captured"}), 201
    else:
        new_entry = Measurement(
            temperature=float(data.get('temperature')),
            humidity=float(data.get('humidity')),
            pressure=float(data.get('pressure'))
        )
        db.session.add(new_entry)
        db.session.commit()
        return jsonify({"status": "recorded"}), 201

# --- INITIALISATION ---
def create_default_users():
    admin_password = os.getenv("ADMIN_PASSWORD")
    if not User.query.filter_by(username="admin").first():
        if not admin_password:
            admin_password = secrets.token_urlsafe(16)
            print(f"\n[SECURITY] Admin password generated: {admin_password}\n")
        admin = User(username="admin", role="admin")
        admin.set_password(admin_password)
        db.session.add(admin)
        db.session.commit()

    # user_password = os.getenv("USER_PASSWORD")
    # if not User.query.filter_by(username="user").first():
    #     if not user_password:
    #         user_password = secrets.token_urlsafe(16)
    #         print(f"\n[SECURITY] User password generated: {user_password}\n")
    #     user = User(username="user", role="user")
    #     user.set_password(user_password)
    #     db.session.add(user)
    #     db.session.commit()

if __name__ == '__main__':
    with app.app_context():
        db.create_all()
        create_default_users()
    app.run(host='0.0.0.0', port=5000)
